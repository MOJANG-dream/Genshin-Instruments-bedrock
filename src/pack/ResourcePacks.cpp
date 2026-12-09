#include "pack/ResourcePacks.h"

#ifdef LL_PLAT_C

#include "ll/api/io/Logger.h"
#include "ll/api/mod/NativeMod.h"
#include "ll/api/service/Bedrock.h"

#include "mc/resources/ResourcePackManager.h"
#include "mc/resources/ResourcePackRepository.h"

#include <filesystem>
#include <string>
#include <system_error>

namespace gi::pack {
namespace {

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

} // namespace

// Both packs are copied next to every profile that has a com.mojang folder.  The
// mod folder itself ( <mod>/resource_packs/<pack> ) is not enough: the game only
// picks up a pack once it sits in a folder it scans, which is why the item icons
// stayed missing while the sounds worked (they are read straight from the files).
bool install() {
    auto mod = ll::mod::NativeMod::current();
    if (!mod) {
        return true;
    }

    auto const root = mod->getModDir();
    auto const resource = root / "resource_packs" / "genshin_instruments";
    auto const behavior = root / "behavior_packs" / "genshin_instruments";

    bool const hasResource = std::filesystem::is_directory(resource);
    bool const hasBehavior = std::filesystem::is_directory(behavior);
    diag(std::string{"packs: bundled resources = "} + (hasResource ? "yes" : "no")
         + ", behaviour = " + (hasBehavior ? "yes" : "no"));

    auto repo = ll::service::bedrock::getResourcePackRepository(true);
    if (!repo) {
        return true;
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
        if (hasResource) {
            copyPackFolder(resource, devResourcePath);
            copyPackFolder(resource, plainResourcePath);
        }
        if (hasBehavior) {
            copyPackFolder(behavior, devBehaviorPath);
            copyPackFolder(behavior, plainBehaviorPath);
        }
    } else {
        if (hasResource) {
            copyIntoProfiles(resource, users, "development_resource_packs");
            copyIntoProfiles(resource, users, "resource_packs");
        }
        if (hasBehavior) {
            copyIntoProfiles(behavior, users, "development_behavior_packs");
            copyIntoProfiles(behavior, users, "behavior_packs");
        }
    }

    repo->refreshPacks();
    diag("packs: refreshed the pack list");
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
