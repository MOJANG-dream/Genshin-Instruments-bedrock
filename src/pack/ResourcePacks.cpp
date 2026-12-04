#include "pack/ResourcePacks.h"

#ifdef LL_PLAT_C

#include "ll/api/io/Logger.h"
#include "ll/api/mod/NativeMod.h"
#include "ll/api/service/Bedrock.h"

#include "mc/resources/ResourcePackManager.h"
#include "mc/resources/ResourcePackRepository.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

namespace gi::pack {
namespace {

void diag(std::string const& what) {
    if (auto mod = ll::mod::NativeMod::current()) {
        mod->getLogger().info("[gi] {}", what);
    }
}

// Copy the behaviour pack next to the profiles the launcher signs in as. The
// behaviour pack only registers the instrument items; the client never had to
// render anything out of it, so no stack hook and no world file is needed.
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

bool install() {
    if (!ll::service::bedrock::getClientInstance()) {
        return true;
    }

    auto repo = ll::service::bedrock::getResourcePackRepository(true);
    if (!repo) {
        return true;
    }

    auto mod = ll::mod::NativeMod::current();
    if (!mod) {
        return true;
    }

    auto const packs    = mod->getModDir() / "packs";
    auto const behavior = packs / "BP" / "genshin_instruments";
    if (!std::filesystem::is_directory(behavior)) {
        diag("packs: the bundled behaviour pack is missing");
        return true;
    }

    auto const&  devBehavior     = repo->getDevelopmentBehaviorPacksPath();
    auto const&  behaviorPacks   = repo->getBehaviorPacksPath();
    std::string  devBehaviorPath = static_cast<std::string const&>(devBehavior);
    std::string  behaviorPath    = static_cast<std::string const&>(behaviorPacks);

    auto const users = usersRootOf(devBehaviorPath.empty() ? behaviorPath : devBehaviorPath);
    if (users.empty()) {
        copyPackFolder(behavior, devBehaviorPath);
        copyPackFolder(behavior, behaviorPath);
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
