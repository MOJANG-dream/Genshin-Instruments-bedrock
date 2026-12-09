#pragma once

namespace gi::pack {

// The packs live in <mod>/resource_packs/genshin_instruments and
// <mod>/behavior_packs/genshin_instruments.  LeviLamina registers those two
// directories as pack sources at start-up and pushes whatever it finds there
// onto the stack (src-client/ll/core/main_win.cpp, InitPacksHook /
// InitPacksHook2 / InitPacksHook3), so there is nothing for us to register or
// enable -- this is only kept as a place to log the layout.
bool install();
void uninstall();

} // namespace gi::pack
