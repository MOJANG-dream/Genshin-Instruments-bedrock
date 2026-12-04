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

// The resource pack travels next to the mod ( <mod>/resource_packs/<pack> ), which
// is where LeviLamina looks for it, so nothing here has to register it.  The
// behaviour pack is different: it only counts once the game scans the development
// folder, so it is copied next to every profile that has a com.mojang folder.
bool install() {
    auto mod = ll::mod::NativeMod::current();
    if (!mod) {
        return true;
    }

    auto const root = mod->getModDir();
    bool       rp   = std::filesystem::is_directory(root / "resource_packs" / "genshin_instruments");
    diag(std::string{"packs: resource pack next to the mod = "} + (rp ? "yes" : "no"));

    auto const behavior = root / "behavior_packs" / "genshin_instruments";
    if (!std::filesystem::is_directory(behavior)) {
        diag("packs: the bundled behaviour pack is missing");
        return true;
    }

    auto repo = ll::service::bedrock::getResourcePackRepository(true);
    if (!repo) {
        return true;
    }

    auto const&  devBehavior   = repo->getDevelopmentBehaviorPacksPath();
    auto const&  behaviorPacks = repo->getBehaviorPacksPath();
    std::string  devPath       = static_cast<std::string const&>(devBehavior);
    std::string  plainPath     = static_cast<std::string const&>(behaviorPacks);

    auto const users = usersRootOf(devPath.empty() ? plainPath : devPath);
    if (users.empty()) {
        copyPackFolder(behavior, devPath);
        copyPackFolder(behavior, plainPath);
    } else {
        copyIntoProfiles(behavior, users, "development_behavior_packs");
        copyIntoProfiles(behavior, users, "behavior_packs");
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
