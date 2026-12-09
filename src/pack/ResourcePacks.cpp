#include "pack/ResourcePacks.h"

#ifdef LL_PLAT_C

#include "mod/Config.h"

#include "ll/api/io/Logger.h"
#include "ll/api/mod/NativeMod.h"
#include "ll/api/service/Bedrock.h"

#include <mc/deps/core/resource/PackType.h>
#include <mc/resources/ResourcePackRepository.h>

#include <cctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>

namespace gi::pack {
namespace {

// Identity of the two packs that ship inside the mod folder.  Both live at version 0.2.0 so the
// world lists below keep matching when only the dll changes.
constexpr char const* kResourceUuid    = "7d3f1a2b-9c4e-4b7a-8f1d-2e6c5a9b0d41";
constexpr char const* kResourceVersion = "[0,2,0]";
constexpr char const* kBehaviorUuid    = "2b6c8e4f-1a3d-4f5b-9c7e-6d2a0b8f4c53";
constexpr char const* kBehaviorVersion = "[0,2,0]";

void diag(std::string const& what) {
    if (auto mod = ll::mod::NativeMod::current()) {
        mod->getLogger().info("[gi] {}", what);
    }
}

// <...>/Users/<profile>/games/com.mojang/<a pack folder>
std::filesystem::path usersRootOf(std::string const& anyPackPath) {
    std::filesystem::path path{anyPackPath};
    if (path.empty()) {
        return {};
    }

    auto const users = path.parent_path().parent_path().parent_path().parent_path();
    if (users.empty() || users.filename() != "Users") {
        return {};
    }
    return users;
}

bool copyPackFolder(std::filesystem::path const& from, std::string const& folder) {
    if (folder.empty() || !std::filesystem::is_directory(from)) {
        return false;
    }

    std::error_code ec;
    std::filesystem::path const target = std::filesystem::path{folder} / "genshin_instruments";
    std::filesystem::remove_all(target, ec);
    std::filesystem::create_directories(target.parent_path(), ec);
    std::filesystem::copy(from, target, std::filesystem::copy_options::recursive, ec);
    if (ec) {
        diag("packs: could not copy into " + folder + ": " + ec.message());
        return false;
    }
    diag("packs: copied " + from.string() + " -> " + target.string());
    return true;
}

void copyIntoProfiles(
    std::filesystem::path const& from,
    std::filesystem::path const& users,
    char const*                  folderName
) {
    if (users.empty()) {
        return;
    }

    std::error_code ec;
    for (auto const& entry : std::filesystem::directory_iterator{users, ec}) {
        if (!entry.is_directory(ec)) {
            continue;
        }

        auto const root = entry.path() / "games" / "com.mojang";
        if (!std::filesystem::is_directory(root, ec)) {
            continue;
        }
        copyPackFolder(from, (root / folderName).string());
    }
}

std::string readFile(std::filesystem::path const& file) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(file, ec)) {
        return {};
    }
    std::ifstream in{file, std::ios::binary};
    if (!in) {
        return {};
    }
    return std::string{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
}

std::string trimmed(std::string const& value) {
    auto const first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return {};
    }
    auto const last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

// Appends one pack entry to a Bedrock world pack list (world_resource_packs.json and
// world_behavior_packs.json).  Existing entries are kept verbatim; a list that already names the
// pack is left alone.  This is the only switch that makes the game load a pack for a world, which
// is why the item icons and the screen art stayed missing without it.
bool ensurePackInList(
    std::filesystem::path const& worldDir,
    char const*                  fileName,
    char const*                  uuid,
    char const*                  version
) {
    auto const  file = worldDir / fileName;
    std::string text = readFile(file);
    if (text.find(uuid) != std::string::npos) {
        return false;
    }

    std::string entries;
    auto const  open  = text.find('[');
    auto const  close = text.rfind(']');
    if (open != std::string::npos && close != std::string::npos && close > open) {
        entries = trimmed(text.substr(open + 1, close - open - 1));
    }

    std::string out{"["};
    if (!entries.empty()) {
        out += entries;
        out += ',';
    }
    out += "{\"pack_id\":\"";
    out += uuid;
    out += "\",\"version\":";
    out += version;
    out += "}]";

    std::error_code ec;
    std::ofstream   o{file, std::ios::binary | std::ios::trunc};
    if (!o) {
        diag("packs: could not write " + file.string());
        return false;
    }
    o << out;
    o.close();
    diag("packs: enabled " + std::string{fileName} + " in world " + worldDir.filename().string());
    return true;
}

void enablePacksInWorlds(std::filesystem::path const& users) {
    if (users.empty()) {
        return;
    }

    std::error_code ec;
    for (auto const& profile : std::filesystem::directory_iterator{users, ec}) {
        if (!profile.is_directory(ec)) {
            continue;
        }

        auto const worlds = profile.path() / "games" / "com.mojang" / "minecraftWorlds";
        if (!std::filesystem::is_directory(worlds, ec)) {
            continue;
        }

        for (auto const& world : std::filesystem::directory_iterator{worlds, ec}) {
            if (!world.is_directory(ec)) {
                continue;
            }
            ensurePackInList(world.path(), "world_resource_packs.json", kResourceUuid, kResourceVersion);
            ensurePackInList(world.path(), "world_behavior_packs.json", kBehaviorUuid, kBehaviorVersion);
        }
    }
}

} // namespace

bool install() {
    auto mod = ll::mod::NativeMod::current();
    if (!mod) {
        return true;
    }

    auto const root      = mod->getModDir();
    auto const resource  = root / "resource_packs" / "genshin_instruments";
    auto const behavior  = root / "behavior_packs" / "genshin_instruments";
    bool const hasRes    = std::filesystem::is_directory(resource);
    bool const hasBehav  = std::filesystem::is_directory(behavior);

    diag(std::string{"packs: bundled resources = "} + (hasRes ? "yes" : "no")
         + ", behaviour = " + (hasBehav ? "yes" : "no"));

    auto repo = ll::service::bedrock::getResourcePackRepository(true);
    if (!repo) {
        return true;
    }

    // A pack only becomes usable once the repository scans it: register the mod's own copy first so
    // refreshPacks() below sees it, then mirror it into the folders the game lists for the player.
    if (hasRes) {
        repo->addCustomResourcePackPath(resource, ::PackType::Resources);
        diag("packs: registered the resource pack with the repository");
    }
    if (hasBehav) {
        repo->addCustomResourcePackPath(behavior, ::PackType::Behavior);
        diag("packs: registered the behaviour pack with the repository");
    }

    auto const& devResource   = repo->getDevelopmentResourcePacksPath();
    auto const& resourcePacks = repo->getResourcePacksPath();
    auto const& devBehavior   = repo->getDevelopmentBehaviorPacksPath();
    auto const& behaviorPacks = repo->getBehaviorPacksPath();

    std::string const devResourcePath   = static_cast<std::string const&>(devResource);
    std::string const plainResourcePath = static_cast<std::string const&>(resourcePacks);
    std::string const devBehaviorPath   = static_cast<std::string const&>(devBehavior);
    std::string const plainBehaviorPath = static_cast<std::string const&>(behaviorPacks);

    auto const users = usersRootOf(devResourcePath.empty() ? plainResourcePath : devResourcePath);
    if (users.empty()) {
        if (hasRes) {
            copyPackFolder(resource, devResourcePath);
            copyPackFolder(resource, plainResourcePath);
        }
        if (hasBehav) {
            copyPackFolder(behavior, devBehaviorPath);
            copyPackFolder(behavior, plainBehaviorPath);
        }
    } else {
        if (hasRes) {
            copyIntoProfiles(resource, users, "development_resource_packs");
            copyIntoProfiles(resource, users, "resource_packs");
        }
        if (hasBehav) {
            copyIntoProfiles(behavior, users, "development_behavior_packs");
            copyIntoProfiles(behavior, users, "behavior_packs");
        }
    }

    repo->refreshPacks();
    diag("packs: refreshed the pack list");

    if (modConfig().autoEnableInWorlds) {
        enablePacksInWorlds(users);
    }

    return true;
}

void uninstall() {}

} // namespace gi::pack

#else // LL_PLAT_C

namespace gi::pack {

bool install() {
    return true;
}
void uninstall() {}

} // namespace gi::pack

#endif // LL_PLAT_C
