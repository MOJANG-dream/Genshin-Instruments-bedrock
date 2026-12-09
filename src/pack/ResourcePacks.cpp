#include "pack/ResourcePacks.h"

#include "ll/api/mod/NativeMod.h"

namespace gi::pack {

bool install() {
    auto mod = ll::mod::NativeMod::current();
    if (!mod) {
        return false;
    }

    // LeviLamina scans <mod dir>/resource_packs and <mod dir>/behavior_packs
    // at start-up and adds those packs to the stacks by itself, so this is a
    // no-op on purpose.  It used to call addCustomResourcePackPath() and to
    // copy packs into the player profile, which registered the same pack a
    // second time and stopped the engine from using the mod-local copy.
    mod->getLogger().info("[gi] packs: relying on LeviLamina to load <mod>/resource_packs and <mod>/behavior_packs");
    return true;
}

void uninstall() {}

} // namespace gi::pack
