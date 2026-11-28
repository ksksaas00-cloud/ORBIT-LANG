#include "orbit/app_engine.hpp"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

int main() {
    const auto root = fs::temp_directory_path() / "orbit_app_engine_01_tests";
    std::error_code ec;
    fs::remove_all(root, ec);

    orbit::app::AppEngine engine(root / "apps");
    const auto created = engine.create("Sample_App-1");
    assert(created.ok);
    assert(fs::exists(root / "apps" / "Sample_App-1" / "app.oapp"));
    assert(fs::exists(root / "apps" / "Sample_App-1" / "main.orb"));

    std::string error;
    const auto manifest = engine.find("Sample_App-1", &error);
    assert(manifest.has_value());
    assert(manifest->name == "Sample_App-1");
    assert(manifest->entry == "main.orb");
    assert(engine.validate(*manifest).ok);

    const auto apps = engine.discover(&error);
    assert(apps.size() == 1);

    const auto badId = engine.create("../escape");
    assert(!badId.ok);

    {
        std::ofstream file(root / "apps" / "Sample_App-1" / "app.oapp", std::ios::trunc);
        file << "format=ORBIT_APP\nname=Bad\nversion=0.1\nentry=../outside.orb\n";
    }
    assert(!engine.find("Sample_App-1", &error).has_value());

    // A lexically safe entry must not escape the package through a symlink.
    const auto outsideEntry = root / "outside.orb";
    {
        std::ofstream file(outsideEntry, std::ios::binary);
        file << "fn main() -> int { return 0; }\n";
    }
    const auto linkedEntry = root / "apps" / "Sample_App-1" / "linked.orb";
    fs::create_symlink(outsideEntry, linkedEntry, ec);
    if (!ec) {
        {
            std::ofstream file(root / "apps" / "Sample_App-1" / "app.oapp", std::ios::trunc);
            file << "format=ORBIT_APP\nname=Sample\nversion=0.1\nentry=linked.orb\n";
        }
        const auto linkedManifest = engine.find("Sample_App-1", &error);
        assert(linkedManifest.has_value());
        assert(!engine.validate(*linkedManifest).ok);
    }

    fs::remove_all(root, ec);
    return 0;
}
