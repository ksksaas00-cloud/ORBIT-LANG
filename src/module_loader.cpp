#include "orbit/module_loader.hpp"

#include "orbit/lexer.hpp"

#include <fstream>
#include <sstream>
#include <system_error>
#include <unordered_set>

namespace orbit {
namespace fs = std::filesystem;

ModuleLoader::ModuleLoader(DiagnosticEngine& diagnostics) : diagnostics_(diagnostics) {}

std::string ModuleLoader::moduleKey(const fs::path& path) {
    std::error_code ec;
    auto canonical = fs::weakly_canonical(path, ec);
    if (ec) canonical = fs::absolute(path, ec).lexically_normal();
    auto key = canonical.generic_string();
#ifdef _WIN32
    for (auto& c : key) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
#endif
    return key;
}

bool ModuleLoader::isVirtualStandardModule(const std::string& name) {
    static const std::unordered_set<std::string> modules = {
        "std.io", "std.math", "std.string", "std.json", "std.net",
        "std.time", "std.system"
    };
    return modules.contains(name);
}

fs::path ModuleLoader::resolveModule(const std::string& moduleName, const fs::path& importer) const {
    std::string relative = moduleName;
    for (auto& c : relative) if (c == '.') c = fs::path::preferred_separator;
    const fs::path modulePath(relative);
    const fs::path importerDirectory = importer.parent_path();
    const std::vector<fs::path> roots = {
        importerDirectory,
        projectRoot_,
        projectRoot_ / "modules",
        projectRoot_ / "stdlib"
    };
    std::error_code ec;
    for (const auto& root : roots) {
        const auto fileCandidate = root / fs::path(relative + ".orb");
        ec.clear();
        if (fs::is_regular_file(fileCandidate, ec) && !ec) return fileCandidate;
        const auto indexCandidate = root / modulePath / "mod.orb";
        ec.clear();
        if (fs::is_regular_file(indexCandidate, ec) && !ec) return indexCandidate;
        const auto mainCandidate = root / modulePath / "main.orb";
        ec.clear();
        if (fs::is_regular_file(mainCandidate, ec) && !ec) return mainCandidate;
    }
    return {};
}

bool ModuleLoader::loadImport(const std::string& moduleName, const fs::path& importer,
                              const SourceLocation& location) {
    if (isVirtualStandardModule(moduleName)) {
        return true;
    }
    const auto resolved = resolveModule(moduleName, importer);
    if (resolved.empty()) {
        diagnostics_.report(location, "module '" + moduleName + "' was not found (searched beside the importer, in modules/, and in stdlib/)");
        return false;
    }
    return loadFile(resolved, &location);
}

bool ModuleLoader::loadFile(const fs::path& file, const SourceLocation* importLocation) {
    std::error_code ec;
    const auto absolute = fs::absolute(file, ec).lexically_normal();
    if (ec || !fs::is_regular_file(absolute, ec) || ec) {
        const auto location = importLocation ? *importLocation : SourceLocation{};
        diagnostics_.report(location, "cannot open source module '" + file.string() + "'");
        return false;
    }

    const auto key = moduleKey(absolute);
    const auto existing = states_.find(key);
    if (existing != states_.end()) {
        if (existing->second == VisitState::Loading) {
            const auto location = importLocation ? *importLocation : SourceLocation{};
            diagnostics_.report(location, "cyclic module import detected at '" + absolute.string() + "'");
            return false;
        }
        return true;
    }
    if (states_.size() >= 256) {
        const auto location = importLocation ? *importLocation : SourceLocation{};
        diagnostics_.report(location, "module graph exceeds the 256-module safety limit");
        return false;
    }

    states_.emplace(key, VisitState::Loading);
    std::ifstream input(absolute, std::ios::binary);
    if (!input) {
        const auto location = importLocation ? *importLocation : SourceLocation{};
        diagnostics_.report(location, "cannot read source module '" + absolute.string() + "'");
        states_.erase(key);
        return false;
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    Lexer lexer(buffer.str(), diagnostics_, absolute.string());
    auto tokens = lexer.scanTokens();

    bool importsOk = true;
    for (std::size_t i = 0; i < tokens.size();) {
        if (tokens[i].kind != TokenKind::KwImport) { ++i; continue; }
        const auto importToken = tokens[i];
        std::size_t j = i + 1;
        if (j >= tokens.size() || tokens[j].kind != TokenKind::Identifier) { ++i; continue; }
        std::string moduleName = tokens[j++].lexeme;
        bool valid = true;
        while (j < tokens.size() && tokens[j].kind != TokenKind::Semicolon &&
               tokens[j].kind != TokenKind::EndOfFile) {
            if (tokens[j].kind != TokenKind::Dot || j + 1 >= tokens.size() ||
                tokens[j + 1].kind != TokenKind::Identifier) { valid = false; break; }
            moduleName += "." + tokens[j + 1].lexeme;
            j += 2;
        }
        if (valid && j < tokens.size() && tokens[j].kind == TokenKind::Semicolon) {
            if (!loadImport(moduleName, absolute, importToken.location)) importsOk = false;
            i = j + 1;
        } else {
            ++i; // Leave malformed syntax for the normal parser diagnostics.
        }
    }

    if (!importsOk || diagnostics_.hasErrors()) {
        states_.erase(key);
        return false;
    }

    if (!tokens.empty() && tokens.back().kind == TokenKind::EndOfFile) tokens.pop_back();
    orderedTokens_.insert(orderedTokens_.end(), tokens.begin(), tokens.end());
    states_[key] = VisitState::Loaded;
    return true;
}

bool ModuleLoader::load(const fs::path& entryFile, std::vector<Token>& outTokens) {
    // A failed load must never leave a previous module's tokens visible to the caller.
    outTokens.clear();
    orderedTokens_.clear();
    states_.clear();
    std::error_code ec;
    const auto absoluteEntry = fs::absolute(entryFile, ec).lexically_normal();
    if (ec) {
        diagnostics_.report({}, "cannot resolve entry source file '" + entryFile.string() + "'");
        return false;
    }
    projectRoot_ = absoluteEntry.parent_path();
    const auto entryDirectoryName = projectRoot_.filename().string();
    if (entryDirectoryName == "src" || entryDirectoryName == "source") {
        projectRoot_ = projectRoot_.parent_path();
    } else {
        // Resolve the actual project root for entry points inside examples/, tests/,
        // or nested application folders. Without this walk, imports from an example
        // could not see the project's top-level stdlib/ and modules/ directories.
        auto candidate = projectRoot_;
        while (!candidate.empty()) {
            std::error_code markerError;
            const bool hasBuildFile = fs::is_regular_file(candidate / "CMakeLists.txt", markerError);
            markerError.clear();
            const bool hasStdlib = fs::is_directory(candidate / "stdlib", markerError);
            markerError.clear();
            const bool hasModules = fs::is_directory(candidate / "modules", markerError);
            if (hasBuildFile || hasStdlib || hasModules) {
                projectRoot_ = candidate;
                break;
            }
            const auto parent = candidate.parent_path();
            if (parent == candidate) break;
            candidate = parent;
        }
    }
    if (!loadFile(absoluteEntry)) return false;
    orderedTokens_.push_back({TokenKind::EndOfFile, "", {0, 1, 1, absoluteEntry.string()}});
    outTokens = std::move(orderedTokens_);
    return !diagnostics_.hasErrors();
}

} // namespace orbit
