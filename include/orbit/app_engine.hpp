#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace orbit::app {

struct AppManifest {
    std::string name;
    std::string version;
    std::string entry;
    std::filesystem::path directory;
};

struct AppResult {
    bool ok{false};
    std::string message;
};

// ORBIT APP ENGINE 0.2: package discovery and manifest validation.
// Execution is delegated to the ORBIT LANG interpreter by ORBIT TERMINAL.
class AppEngine {
public:
    explicit AppEngine(std::filesystem::path applicationsDirectory = "apps");

    const std::filesystem::path& applicationsDirectory() const noexcept;
    std::vector<AppManifest> discover(std::string* error = nullptr) const;
    std::optional<AppManifest> find(const std::string& id, std::string* error = nullptr) const;
    AppResult validate(const AppManifest& manifest) const;
    AppResult create(const std::string& id) const;

private:
    std::filesystem::path applicationsDirectory_;
    std::optional<AppManifest> readManifest(const std::filesystem::path& directory,
                                            std::string* error) const;
};

} // namespace orbit::app
