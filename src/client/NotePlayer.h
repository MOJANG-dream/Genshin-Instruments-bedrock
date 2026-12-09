#pragma once

#include "instrument/Instruments.h"

namespace gi::client {

// Plays one note on the local sound engine (zero latency) and, when relay is
// enabled, tells the server so nearby players hear it too.
void playNote(InstrumentDef const& def, int cell, int transposeOctaves, float volumeScale);

// Held notes: press starts the sample, hold turns it into a looping voice once
// the key has been down for a moment, release stops it. The Java mod plays a
// sustained note for as long as the key is held, so a tap is a single sample and
// a hold keeps sounding.
void pressNote(InstrumentDef const& def, int cell, int transposeOctaves, float volumeScale);
void holdNote(int cell);
void releaseNote(int cell);
void releaseAllNotes();

// Tells the server the screen was closed.
void notifyScreenClosed();

} // namespace gi::client
