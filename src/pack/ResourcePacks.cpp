#include "pack/ResourcePacks.h"

#ifdef LL_PLAT_C

#include "ll/api/io/Logger.h"
#include "ll/api/mod/NativeMod.h"

#include <filesystem>

namespace gi::pack {
namespace {

void diag(std::string const& what) {
    if (auto mod = ll::mod::NativeMod::current()) {
        mod->getLogger().info("[gi] {}", what);
    }
}

} // namespace

// The packs now live in <mod dir>/resource_packs/<pack> and
// <mod dir>/behavior_packs/<pack>, which is the layout LeviLamina scans at
// start-up (the same one every other mod uses). Nothing has to be registered,
// copied into the profile, or injected into the pack stack, so this only reports
// what it found.
bool install() {
    auto mod = ll::mod::NativeMod::current();
    if (!mod) {
        return true;
    }

    auto const root = mod->getModDir();
    bool       rp   = std::filesystem::is_directory(root / "resource_packs" / "genshin_instruments");
    bool       bp   = std::filesystem::is_directory(root / "behavior_packs" / "genshin_instruments");
    diag(std::string{"packs: resource pack next to the mod = "} + (rp ? "yes" : "no"));
    diag(std::string{"packs: behaviour pack next to the mod = "} + (bp ? "yes" : "no"));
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
