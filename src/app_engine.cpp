#include "orbit/app_engine.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <system_error>
#include <unordered_map>

namespace orbit::app {
namespace fs = std::filesystem;

namespace {
std::string trim(std::string value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = value.find_last_not_of(" \t\r\n");
    value = value.substr(first, last - first + 1);
    if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
        value = value.substr(1, value.size() - 2);
    return value;
}

bool validId(const std::string& id) {
    if (id.empty() || id == "." || id == "..") return false;
    return std::all_of(id.begin(), id.end(), [](unsigned char c) {
        return std::isalnum(c) || c == '_' || c == '-';
    });
}

bool safeEntry(const std::string& entry) {
    if (entry.empty()) return false;
    const fs::path path(entry);
    if (path.is_absolute() || path.has_root_name()) return false;
    for (const auto& part : path) if (part == "..") return false;
    return path.extension() == ".orb";
}

bool resolvesInside(const fs::path& directory, const fs::path& entry,
                    std::error_code& error) {
    const fs::path canonicalDirectory = fs::canonical(directory, error);
    if (error) return false;

    const fs::path canonicalEntry = fs::canonical(entry, error);
    if (error) return false;

    const fs::path relative = canonicalEntry.lexically_relative(canonicalDirectory);
    if (relative.empty() || relative.is_absolute()) return false;
    const auto first = relative.begin();
    return first != relative.end() && *first != "..";
}
} // namespace

AppEngine::AppEngine(fs::path applicationsDirectory)
    : applicationsDirectory_(std::move(applicationsDirectory)) {}

const fs::path& AppEngine::applicationsDirectory() const noexcept {
    return applicationsDirectory_;
}

std::optional<AppManifest> AppEngine::readManifest(const fs::path& directory,
                                                     std::string* error) const {
    const fs::path manifestPath = directory / "app.oapp";
    std::ifstream file(manifestPath, std::ios::binary);
    if (!file) {
        if (error) *error = "missing app.oapp in '" + directory.string() + "'";
        return std::nullopt;
    }

    std::unordered_map<std::string, std::string> values;
    std::string line;
    std::size_t lineNumber = 0;
    while (std::getline(file, line)) {
        ++lineNumber;
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        const auto equals = line.find('=');
        if (equals == std::string::npos) {
            if (error) *error = "app.oapp:" + std::to_string(lineNumber) + ": expected key=value";
            return std::nullopt;
        }
        const auto key = trim(line.substr(0, equals));
        const auto value = trim(line.substr(equals + 1));
        if (key.empty() || value.empty()) {
            if (error) *error = "app.oapp:" + std::to_string(lineNumber) + ": empty key or value";
            return std::nullopt;
        }
        if (!values.emplace(key, value).second) {
            if (error) *error = "app.oapp:" + std::to_string(lineNumber) + ": duplicate key '" + key + "'";
            return std::nullopt;
        }
    }

    if (!values.contains("format") || values["format"] != "ORBIT_APP") {
        if (error) *error = "app.oapp: expected format=ORBIT_APP";
        return std::nullopt;
    }
    if (!values.contains("name") || !values.contains("version") || !values.contains("entry")) {
        if (error) *error = "app.oapp: required keys are name, version, and entry";
        return std::nullopt;
    }

    AppManifest result;
    result.name = values["name"];
    result.version = values["version"];
    result.entry = values["entry"];
    result.directory = directory;
    if (!safeEntry(result.entry)) {
        if (error) *error = "app.oapp: entry must be a relative .orb path without '..'";
        return std::nullopt;
    }
    return result;
}

std::vector<AppManifest> AppEngine::discover(std::string* error) const {
    std::vector<AppManifest> apps;
    std::error_code ec;
    if (!fs::exists(applicationsDirectory_, ec)) {
        if (ec && error) *error = ec.message();
        return apps;
    }
    if (!fs::is_directory(applicationsDirectory_, ec)) {
        if (error) *error = "applications path is not a directory: " + applicationsDirectory_.string();
        return apps;
    }
    for (fs::directory_iterator it(applicationsDirectory_, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_directory(ec) || ec) continue;
        std::string ignored;
        auto manifest = readManifest(it->path(), &ignored);
        if (manifest) apps.push_back(std::move(*manifest));
    }
    if (ec && error) *error = ec.message();
    std::sort(apps.begin(), apps.end(), [](const auto& a, const auto& b) {
        return a.name < b.name;
    });
    return apps;
}

std::optional<AppManifest> AppEngine::find(const std::string& id, std::string* error) const {
    if (!validId(id)) {
        if (error) *error = "invalid application id; use letters, digits, '_' or '-'";
        return std::nullopt;
    }
    return readManifest(applicationsDirectory_ / id, error);
}

AppResult AppEngine::validate(const AppManifest& manifest) const {
    if (manifest.name.empty()) return {false, "application name is empty"};
    if (manifest.version.empty()) return {false, "application version is empty"};
    if (!safeEntry(manifest.entry)) return {false, "entry path is unsafe or is not an .orb file"};
    std::error_code ec;
    const auto entryPath = manifest.directory / fs::path(manifest.entry);
    if (!fs::is_regular_file(entryPath, ec) || ec)
        return {false, "entry file not found: " + entryPath.string()};
    ec.clear();
    if (!resolvesInside(manifest.directory, entryPath, ec)) {
        if (ec) return {false, "cannot resolve application entry path: " + ec.message()};
        return {false, "application entry resolves outside its package directory"};
    }
    return {true, "application package is valid"};
}

AppResult AppEngine::create(const std::string& id) const {
    if (!validId(id)) return {false, "invalid application id; use letters, digits, '_' or '-'"};
    std::error_code ec;
    fs::create_directories(applicationsDirectory_, ec);
    if (ec) return {false, "cannot create applications directory: " + ec.message()};
    const fs::path root = applicationsDirectory_ / id;
    if (fs::exists(root, ec)) return {false, "application already exists: " + root.string()};
    if (!fs::create_directories(root / "assets", ec) || ec)
        return {false, "cannot create application folder: " + ec.message()};

    std::ofstream manifest(root / "app.oapp", std::ios::binary);
    manifest << "# ORBIT APP package manifest\n"
             << "format=ORBIT_APP\n"
             << "name=" << id << "\n"
             << "version=0.1.0\n"
             << "entry=main.orb\n";
    std::ofstream mainFile(root / "main.orb", std::ios::binary);
    mainFile << "fn main() -> int {\n"
             << "    print(\"Hello from " << id << "!\");\n"
             << "    return 0;\n"
             << "}\n";
    if (!manifest || !mainFile) {
        fs::remove_all(root, ec);
        return {false, "could not write application files"};
    }
    return {true, "created application: " + root.string()};
}

} // namespace orbit::app
