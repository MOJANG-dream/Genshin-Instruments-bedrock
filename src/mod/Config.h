#pragma once

#include <string>

namespace gi {

// Persisted as <mod>/config/config.json. Keep the field set flat and primitive:
// it is serialised by ll::config, which reflects plain aggregates.
struct Config {
    int version = 1;

    // --- how the instrument screen is opened ---------------------------------
    bool enableItemTrigger  = true;  // right-click an instrument item (needs the BP)
    bool autoEnableInWorlds = false; // add both packs to every world's pack lists
    std::string defaultInstrument = "windsong_lyre";

    // --- playback ------------------------------------------------------------
    bool  playLocally       = true;  // client plays its own notes for zero latency
    bool  relayToNearby     = true;  // server echoes notes to nearby players
    bool  relayToSelf       = false; // ...including the player who played it
    float relayVolumeScale  = 1.0f;
    float localVolumeScale  = 1.0f;
    int   relayRadius       = 32;   // blocks
    bool  useStereo         = false;

    // --- screen --------------------------------------------------------------
    bool showKeyLabels      = true;
    bool showBackground     = true; // staff lines and clefs, like the Java screen
    bool showPanel          = false; // the solid plate behind the board
    int  transposeOctaves   = 0;    // -2..2, added on top of the 3 octave grid

    bool enableDebugLog     = false;
};

Config& modConfig();

} // namespace gi
