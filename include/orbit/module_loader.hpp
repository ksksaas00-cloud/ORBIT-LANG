#pragma once

#include "orbit/diagnostic.hpp"
#include "orbit/token.hpp"

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace orbit {

// Loads a source file and its imports in dependency-first order. Imported
// declarations share the current global namespace; imports are intentionally
// source modules, not namespace-qualified packages in this first revision.
class ModuleLoader {
public:
    explicit ModuleLoader(DiagnosticEngine& diagnostics);
    bool load(const std::filesystem::path& entryFile, std::vector<Token>& outTokens);

private:
    enum class VisitState { Loading, Loaded };
    DiagnosticEngine& diagnostics_;
    std::filesystem::path projectRoot_;
    std::vector<Token> orderedTokens_;
    std::unordered_map<std::string, VisitState> states_;

    bool loadFile(const std::filesystem::path& file, const SourceLocation* importLocation = nullptr);
    bool loadImport(const std::string& moduleName, const std::filesystem::path& importer,
                    const SourceLocation& location);
    std::filesystem::path resolveModule(const std::string& moduleName,
                                         const std::filesystem::path& importer) const;
    static bool isVirtualStandardModule(const std::string& moduleName);
    static std::string moduleKey(const std::filesystem::path& path);
};

} // namespace orbit
