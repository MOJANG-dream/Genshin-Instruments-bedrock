#include "pack/ResourcePacks.h"

#ifdef LL_PLAT_C

#include "ll/api/io/Logger.h"
#include "ll/api/memory/Hook.h"
#include "ll/api/mod/NativeMod.h"
#include "ll/api/service/Bedrock.h"

#include "mc/deps/core/file/PathView.h"
#include "mc/deps/core/resource/PackIdVersion.h"
#include "mc/deps/core/resource/PackType.h"
#include "mc/resources/PackInstance.h"
#include "mc/resources/Pack.h"
#include "mc/resources/PackSettingsFactory.h"
#include "mc/resources/ResourcePack.h"
#include "mc/resources/ResourcePackManager.h"
#include "mc/resources/ResourcePackRepository.h"
#include "mc/resources/ResourcePackSelectionPolicy.h"
#include "mc/resources/ResourcePackStack.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace gi::pack {
namespace {

// header uuid + version of data/packs/*/manifest.json. Bump the version
// whenever the content of a pack changes: the game caches loaded packs by
// uuid+version and would otherwise keep serving stale sounds/textures.
constexpr char kResourcePackIdVersion[] = "7d3f1a2b-9c4e-4b7a-8f1d-2e6c5a9b0d41_0.2.0";
// Behaviour pack id; kept here so the two manifests and this file cannot drift
// apart. The pack itself is loaded per world (see docs/BUILD.md).
[[maybe_unused]] constexpr char kBehaviorPackIdVersion[] = "2b6c8e4f-1a3d-4f5b-9c7e-6d2a0b8f4c53_0.2.0";

void diag(std::string_view what) {
    if (auto mod = ll::mod::NativeMod::current()) {
        mod->getLogger().info("[gi] {}", what);
    }
}

// Development packs are scanned at start-up and are enabled for every world
// without touching the world settings, which is exactly what a mod-bundled pack
// needs: the composed stack alone leaves the icons and the sound events unknown
// to the client until a world is reloaded with the pack enabled by hand.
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

// The repository hands out the pack folders under Users\Shared, but the game
// reads the client's packs from the profile it signed in with
// (Users\<xuid>\games\com.mojang). Mirroring the pack into every profile that has
// a com.mojang folder makes it show up wherever the launcher logs in.
std::filesystem::path usersRootOf(std::string const& anyPackPath) {
    std::filesystem::path path{anyPackPath};
    if (path.empty()) {
        return {};
    }

    // <...>/Users/<profile>/games/com.mojang/<a pack folder>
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

// A pack that is merely present is not a pack that is applied: the client only
// applies what the world asks for, so the world settings have to list it. These
// two ids must match the manifests and the id strings above.
constexpr char kResourcePackUuid[]        = "7d3f1a2b-9c4e-4b7a-8f1d-2e6c5a9b0d41";
constexpr char kResourcePackVersionText[] = "0, 2, 0";
constexpr char kBehaviorPackUuid[]        = "2b6c8e4f-1a3d-4f5b-9c7e-6d2a0b8f4c53";
constexpr char kBehaviorPackVersionText[] = "0, 2, 0";

std::string packEntry(char const* id, char const* version) {
    std::string text{"  {\n    \"pack_id\": \""};
    text += id;
    text += "\",\n    \"version\": [";
    text += version;
    text += "]\n  }";
    return text;
}

// Appends the entry to a pack list, keeping whatever else is already enabled
// there. The files are small flat arrays, so they are edited as text instead of
// pulling a JSON library into the build.
[[maybe_unused]] bool ensurePackInList(std::filesystem::path const& list, char const* id, char const* version) {
    std::string text;
    if (std::ifstream in{list, std::ios::binary}; in) {
        text.assign(std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{});
    }
    if (text.find(id) != std::string::npos) {
        return false;
    }

    auto const isSpace = [](char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };

    if (text.rfind("\xEF\xBB\xBF", 0) == 0) {
        text.erase(0, 3);
    }
    while (!text.empty() && isSpace(text.back())) {
        text.pop_back();
    }

    auto const entry = packEntry(id, version);
    auto const close = text.rfind(']');
    if (close == std::string::npos || text.substr(0, close).find('{') == std::string::npos) {
        text = "[\n" + entry + "\n]\n";
    } else {
        auto body = text.substr(0, close);
        while (!body.empty() && isSpace(body.back())) {
            body.pop_back();
        }
        text = body + ",\n" + entry + "\n]\n";
    }

    std::ofstream out{list, std::ios::binary | std::ios::trunc};
    if (!out) {
        diag("packs: could not write " + list.string());
        return false;
    }
    out << text;
    return true;
}

[[maybe_unused]] void enablePacksInWorlds(std::filesystem::path const& users) {
    if (users.empty()) {
        return;
    }

    std::error_code ec;
    int             touched  = 0;
    for (auto const& profile : std::filesystem::directory_iterator{users, ec}) {
        if (!profile.is_directory(ec)) {
            continue;
        }

        auto const comMojang = profile.path() / "games" / "com.mojang";
        if (!std::filesystem::is_directory(comMojang, ec)) {
            continue;
        }

        auto const worlds = comMojang / "minecraftWorlds";
        if (!std::filesystem::is_directory(worlds, ec)) {
            continue;
        }

        for (auto const& world : std::filesystem::directory_iterator{worlds, ec}) {
            if (!world.is_directory(ec) || !std::filesystem::is_regular_file(world.path() / "level.dat", ec)) {
                continue;
            }

            bool const resource = ensurePackInList(
                world.path() / "world_resource_packs.json",
                kResourcePackUuid,
                kResourcePackVersionText
            );
            bool const behavior = ensurePackInList(
                world.path() / "world_behavior_packs.json",
                kBehaviorPackUuid,
                kBehaviorPackVersionText
            );
            if (resource || behavior) {
                ++touched;
                diag("packs: enabled in world " + world.path().filename().string());
            }
        }
    }

    diag("packs: enabled in " + std::to_string(touched) + " world(s)");
}

// The client only honours the packs that end up on the stack built by
// composeFullStack; _composeFullStack fills the manager's own cache and is not
// what the client renders from. The pack is therefore rebuilt into the finished
// stack at index 0, the way sh-ayu/JavaChat pins its bundled UI pack: highest
// priority, with the pack settings the repository resolved for it (a null
// settings pointer leaves the pack disabled even when it is on the stack).
::PackSettings* settingsFor(::ResourcePack& pack, ::ResourcePackRepository& repo) {
    auto const& impl = pack.mImpl.get();
    if (!impl) {
        return nullptr;
    }
    auto const& inner = impl->mPack.get();
    if (!inner) {
        return nullptr;
    }
    auto const* manifest = inner->mManifest.get();
    if (!manifest) {
        return nullptr;
    }
    return repo.getPackSettingsFactory().getPackSettings(*manifest, std::nullopt);
}

LL_TYPE_INSTANCE_HOOK(
    ComposeStackHook,
    HookPriority::High,
    ResourcePackManager,
    &ResourcePackManager::composeFullStack,
    int,
    ::ResourcePackStack&       output,
    ::ResourcePackStack const& globalStack,
    ::ResourcePackStack const& levelStack
) {
    int const result = origin(output, globalStack, levelStack);

    // Server side: the stack there is only used to validate what players send,
    // and it must not gain packs the world did not enable.
    if (!ll::service::bedrock::getClientInstance()) {
        return result;
    }

    auto repo = ll::service::bedrock::getResourcePackRepository(true);
    if (!repo) {
        return result;
    }

    auto pack = repo->getResourcePackSatisfiesPackId(
        PackIdVersion::fromString(kResourcePackIdVersion),
        false,
        ::ResourcePackSelectionPolicy::PreferDevelopmentIfSameOrNewer
    );
    if (!pack) {
        static bool warned = false;
        if (!warned) {
            warned = true;
            diag("packs: resource pack not found while composing the stack");
        }
        return result;
    }

    auto& entries = output.mStack.get();
    if (!entries.empty() && entries.front().mPack.get().get() == pack.get()) {
        return result; // already pinned
    }

    // What the pack itself can serve is worth knowing whether or not pinning works.
    diag(
        pack->hasResource(::Core::PathView{"textures/items/windsong_lyre.png"}, -1)
            ? "packs: the pack serves its item textures"
            : "packs: the pack does NOT serve its item textures"
    );
    diag(
        pack->hasResource(::Core::PathView{"sounds/sound_definitions.json"}, -1)
            ? "packs: the pack serves its sound definitions"
            : "packs: the pack does NOT serve its sound definitions"
    );

    // PackInstance cannot be copied (its PackReport ops are MCNAPI), so the
    // existing entries are remembered by pointer and rebuilt through add().
    struct Kept {
        std::shared_ptr<::ResourcePack> pack;
        int                             subpack  = -1;
        ::PackSettings*                 settings = nullptr;
        ::PackStats                     stats{};
        uchar                           revision    = 0;
        bool                            dependent   = false;
    };
    std::vector<Kept> kept;
    kept.reserve(entries.size());
    for (auto const& instance : entries) {
        if (instance.mPack.get().get() == pack.get()) {
            continue;
        }
        Kept k;
        k.pack      = instance.mPack.get();
        k.subpack   = instance.mSubpackIndex;
        k.settings  = instance.mPackSettings;
        k.stats     = instance.mStats.get();
        k.revision  = instance.mRevision;
        k.dependent = false;
        kept.push_back(std::move(k));
    }

    std::vector<::PackInstance> backup;
    backup.swap(entries);

    bool   ok          = false;
    size_t rebuiltSize = 0;
    try {
        auto const& baseRepo = static_cast<::IResourcePackRepository const&>(*repo);

        ::PackSettings* settings = settingsFor(*pack, *repo);
        diag(settings ? "packs: resolved the pack settings" : "packs: no pack settings (the pack would stay switched off)");
        output.add(::PackInstance{pack, -1, false, settings}, baseRepo, false);
        if (!entries.empty()) {
            auto const& top = entries.front();
            diag(
                "packs: after add() the top entry is "
                + std::string{top.mPack.get().get() == pack.get() ? "the genshin pack" : "another pack"}
                + ", settings " + (top.mPackSettings != nullptr ? "set" : "null")
            );
        }
        for (auto& k : kept) {
            if (!k.pack) {
                continue;
            }
            output.add(::PackInstance{k.pack, k.subpack, k.dependent, k.settings}, baseRepo, k.dependent);
        }
        rebuiltSize = entries.size();
        // add() may append more than one entry for a pack (dependencies, subpacks), so the
        // only thing worth asserting is that our pack ended up on top.
        ok = !entries.empty() && entries.front().mPack.get().get() == pack.get() && rebuiltSize >= kept.size();
    } catch (...) {
        ok = false;
    }

    if (!ok) {
        entries.swap(backup);
        diag("packs: could not pin the resource pack (kept " + std::to_string(kept.size()) + ", rebuilt " + std::to_string(rebuiltSize) + ")");
        return result;
    }

    diag("packs: pinned the resource pack at stack[0] (" + std::to_string(entries.size()) + " entries)");
    return result;
}

// composeFullStack builds a temporary stack for its caller; what the client
// actually loads from are the manager's own global/level stacks. Put the pack at
// the head of both so whichever one the platform uses already contains it.
LL_TYPE_INSTANCE_HOOK(
    ManagerRestackHook,
    HookPriority::High,
    ResourcePackManager,
    &ResourcePackManager::_composeFullStack,
    void
) {
    origin();

    if (!ll::service::bedrock::getClientInstance()) {
        return;
    }
    auto repo = ll::service::bedrock::getResourcePackRepository(true);
    if (!repo) {
        return;
    }
    auto pack = repo->getResourcePackSatisfiesPackId(
        PackIdVersion::fromString(kResourcePackIdVersion),
        false,
        ::ResourcePackSelectionPolicy::PreferDevelopmentIfSameOrNewer
    );
    if (!pack) {
        return;
    }
    ::PackSettings* settings = settingsFor(*pack, *repo);

    auto pin = [&pack, settings](char const* label, ::std::unique_ptr<::ResourcePackStack>& stackPtr) {
        if (!stackPtr) {
            diag(std::string{"packs: "} + label + " stack is null");
            return;
        }
        auto&  entries = stackPtr->mStack.get();
        size_t before  = entries.size();
        bool   head    = !entries.empty() && entries.front().mPack.get().get() == pack.get();
        if (!head) {
            entries.erase(
                std::remove_if(
                    entries.begin(),
                    entries.end(),
                    [&pack](::PackInstance const& instance) { return instance.mPack.get().get() == pack.get(); }
                ),
                entries.end()
            );
            entries.insert(entries.begin(), ::PackInstance{pack, -1, false, settings});
        }
        char const* where = entries.empty() ? "empty"
                            : (entries.front().mPack.get().get() == pack.get() ? "head is the genshin pack" : "head is another pack");
        diag(
            std::string{"packs: "} + label + " stack " + std::to_string(before) + " -> " + std::to_string(entries.size())
            + ", " + where
        );
    };

    pin("global", mGlobalStack);
    pin("level", mLevelStack);
}

} // namespace

bool install() {
    auto repo = ll::service::bedrock::getResourcePackRepository(true);
    auto mod  = ll::mod::NativeMod::current();
    if (!repo || !mod) {
        return false;
    }

    std::filesystem::path const packs = mod->getModDir() / "packs";

    // addCustomResourcePackPath only registers a directory to scan; the resource
    // pack itself is pushed onto the stack by the hook above. The behaviour pack
    // is registered so it can be picked up by a world, but it is not stacked.
    repo->addCustomResourcePackPath(packs / "RP", PackType::Resources);
    repo->addCustomResourcePackPath(packs / "BP", PackType::Behavior);

    // Belt and braces: a copy in the development folder is loaded for every world
    // by the game itself, so the textures and the sound events exist even when the
    // composed stack is built before this mod registered its packs.
    bool changed = false;
    // getDevelopment...Path() returns a const PathBuffer; PathBuffer::get() is not
    // const, and its explicit conversion operator is the const-friendly way in.
    auto const& devResources = repo->getDevelopmentResourcePacksPath();
    auto const& devBehavior  = repo->getDevelopmentBehaviorPacksPath();
    auto const  devResourcesString = std::string{static_cast<std::string const&>(devResources)};
    changed |= copyPackFolder(
        packs / "RP" / "genshin_instruments",
        std::string{static_cast<std::string const&>(devResources)}
    );
    changed |= copyPackFolder(
        packs / "BP" / "genshin_instruments",
        std::string{static_cast<std::string const&>(devBehavior)}
    );
    // Also drop a copy into the ordinary pack folders: even if the development
    // folders are ignored by this build, the pack then shows up in the in-game
    // pack list where it can be enabled by hand.
    changed |= copyPackFolder(
        packs / "RP" / "genshin_instruments",
        std::string{static_cast<std::string const&>(repo->getResourcePacksPath())}
    );
    changed |= copyPackFolder(
        packs / "BP" / "genshin_instruments",
        std::string{static_cast<std::string const&>(repo->getBehaviorPacksPath())}
    );

    // Mirror into every signed-in profile as well: the repository paths above all
    // live under Users\Shared, while the running client reads
    // Users\<xuid>\games\com.mojang.
    auto const users = usersRootOf(devResourcesString);
    if (!users.empty()) {
        copyIntoProfiles(packs / "RP" / "genshin_instruments", users, "development_resource_packs");
        copyIntoProfiles(packs / "RP" / "genshin_instruments", users, "resource_packs");
        copyIntoProfiles(packs / "BP" / "genshin_instruments", users, "development_behavior_packs");
        copyIntoProfiles(packs / "BP" / "genshin_instruments", users, "behavior_packs");
        // The world files are left alone on purpose: every other LeviLamina mod
        // makes its packs available without editing what a world has enabled.
        changed = true;
    }

    if (changed) {
        repo->refreshPacks();
        diag("packs: refreshed the pack list");
    }

    auto probe = repo->getResourcePackForPackId(PackIdVersion::fromString(kResourcePackIdVersion));
    diag(probe ? "packs: repository knows the resource pack" : "packs: repository does NOT know the resource pack");
    diag("packs: user dir = " + users.string());
    diag("packs: resource dir = " + std::string{static_cast<std::string const&>(repo->getResourcePacksPath())});

    bool const hooked = ComposeStackHook::hook() == 0;
    diag(hooked ? "packs: stack hook installed" : "packs: stack hook failed");
    bool const restacked = ManagerRestackHook::hook() == 0;
    diag(restacked ? "packs: manager hook installed" : "packs: manager hook failed");
    return true;
}

void uninstall() {
    ManagerRestackHook::unhook();
    ComposeStackHook::unhook();
}

} // namespace gi::pack

#else // LL_PLAT_C

namespace gi::pack {

bool install() { return true; }
void uninstall() {}

} // namespace gi::pack

#endif
