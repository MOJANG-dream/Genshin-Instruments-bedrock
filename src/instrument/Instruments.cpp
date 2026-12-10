#include "instrument/Instruments.h"

#include <array>
#include <cmath>
#include <cstdio>

namespace gi {
namespace {

// rows / cols / rowMajor are the grid shape and keySet picks the keyboard;
// see the header for both.
constexpr std::array<InstrumentDef, 7> kInstruments{{
    {"windsong_lyre", "Windsong Lyre", "风物之诗琴", "windsong_lyre", 21, false, false, true, 7, 3, false, 0},
    {"floral_zither", "Floral Zither", "镜花之琴", "floral_zither_new", 21, false, false, false, 7, 3, false, 0},
    {"vintage_lyre", "Vintage Lyre", "老旧的诗琴", "vintage_lyre", 21, false, false, false, 7, 3, false, 0},
    // Two rows of two: don on the top row (S/K), ka on the bottom one (A/L).
    {"glorious_drum", "Arataki's Great and Glorious Drum", "荒泷·盛世豪鼓", "glorious_drum", 2, true, true, true, 2, 2, true, 2},
    {"nightwind_horn", "Nightwind Horn", "晚风圆号", "nightwind_horn_attack", 14, false, false, true, 7, 3, false, 0},
    {"ukulele", "Ukulele", "悠可琴", "ukulele", 21, false, false, false, 7, 3, false, 0},
    // Two rows of four: the samples run left to right, top row first.
    {"djem_djem_drum", "Djem Djem Drum", "金贝鼓", "djem_djem_drum", 8, true, false, false, 2, 4, true, 1},
}};

// Three-octave grid: cells 0..6 are the bottom row (lowest octave), 7..13 the
// middle and 14..20 the top one.
constexpr std::array<int, kCells> kKeyCodes{{
    'Z', 'X', 'C', 'V', 'B', 'N', 'M',
    'A', 'S', 'D', 'F', 'G', 'H', 'J',
    'Q', 'W', 'E', 'R', 'T', 'Y', 'U',
}};

constexpr std::array<char const*, kCells> kKeyLabels{{
    "Z", "X", "C", "V", "B", "N", "M",
    "A", "S", "D", "F", "G", "H", "J",
    "Q", "W", "E", "R", "T", "Y", "U",
}};

// Djem djem drum: the Java mod maps its top row to A S D F and its bottom row
// to Q W E R (InstrumentKeyMappings.GRID_INSTRUMENT_MAPPINGS[1 - row][column]).
constexpr std::array<int, 8> kDjemKeyCodes{{'A', 'S', 'D', 'F', 'Q', 'W', 'E', 'R'}};

constexpr std::array<char const*, 8> kDjemKeyLabels{{"A", "S", "D", "F", "Q", "W", "E", "R"}};

// Glorious drum: InstrumentKeyMappings.DON = (S, K) and KA = (A, L).
constexpr std::array<int, 4> kGloriousKeyCodes{{'S', 'K', 'A', 'L'}};

constexpr std::array<char const*, 4> kGloriousKeyLabels{{"S", "K", "A", "L"}};

constexpr std::array<char const*, 4> kGloriousNoteNames{{"Don", "Don", "Ka", "Ka"}};

bool usesLayout(InstrumentDef const& def, int keySet) { return def.keySet == keySet; }

} // namespace

std::span<InstrumentDef const> allInstruments() { return kInstruments; }

InstrumentDef const* findInstrument(std::string_view id) {
    for (auto const& def : kInstruments) {
        if (def.id == id) {
            return &def;
        }
    }
    return nullptr;
}

InstrumentDef const& instrumentAt(int index) {
    if (index < 0 || index >= static_cast<int>(kInstruments.size())) {
        return kInstruments.front();
    }
    return kInstruments[static_cast<size_t>(index)];
}

int instrumentIndex(std::string_view id) {
    for (size_t i = 0; i < kInstruments.size(); ++i) {
        if (kInstruments[i].id == id) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

std::string soundNameFor(InstrumentDef const& def, int cell, bool stereo) {
    std::string name{"genshin."};
    name += def.soundGroup;
    name += '.';

    bool useStereo = stereo && def.hasStereo;
    if (def.named) {
        // Don is the first half of the cells, ka the second.
        bool const isDon = (cell < cellsOf(def) / 2);
        name += isDon ? "don" : "ka";
        if (isDon) {
            useStereo = false;
        }
    } else {
        char buf[8];
        std::snprintf(buf, sizeof(buf), "%d", cell % def.sampleCount);
        name += buf;
    }

    if (useStereo) {
        name += "_stereo";
    }
    return name;
}

float pitchFor(InstrumentDef const& def, int cell, int transposeOctaves) {
    if (def.named) {
        return 1.0f; // don/ka are one-shots, no pitch maths
    }
    // A grid with more cells than samples repeats the samples octave by octave;
    // drums keep their register instead of following Shift/Alt. The djem djem
    // drum has exactly one sample per cell, so nothing is transposed there.
    int const wrap    = cell / def.sampleCount;
    int const octaves = wrap + (def.percussion ? 0 : transposeOctaves);
    return std::pow(2.0f, static_cast<float>(12 * octaves) / 12.0f);
}

int cellForKeyCode(InstrumentDef const& def, int vkCode) {
    int const count = cellsOf(def);
    if (usesLayout(def, 1) && count == static_cast<int>(kDjemKeyCodes.size())) {
        for (int i = 0; i < count; ++i) {
            if (kDjemKeyCodes[static_cast<size_t>(i)] == vkCode) {
                return i;
            }
        }
        return -1;
    }
    if (usesLayout(def, 2) && count == static_cast<int>(kGloriousKeyCodes.size())) {
        for (int i = 0; i < count; ++i) {
            if (kGloriousKeyCodes[static_cast<size_t>(i)] == vkCode) {
                return i;
            }
        }
        return -1;
    }
    for (int i = 0; i < count; ++i) {
        if (kKeyCodes[static_cast<size_t>(i)] == vkCode) {
            return i;
        }
    }
    return -1;
}

char const* keyLabelFor(InstrumentDef const& def, int cell) {
    if (cell < 0 || cell >= cellsOf(def)) {
        return "";
    }
    if (usesLayout(def, 1) && cell < static_cast<int>(kDjemKeyLabels.size())) {
        return kDjemKeyLabels[static_cast<size_t>(cell)];
    }
    if (usesLayout(def, 2) && cell < static_cast<int>(kGloriousKeyLabels.size())) {
        return kGloriousKeyLabels[static_cast<size_t>(cell)];
    }
    return kKeyLabels[static_cast<size_t>(cell)];
}

// Note names as the Java mod draws them on the keys. The three-octave grid has
// the lowest note (C) at the bottom, so row 0 on screen is B.
constexpr std::array<char const*, kRows> kNoteNames{{"C", "D", "E", "F", "G", "A", "B"}};

// DjemDjemDrumScreen.NOTE_LAYOUT in the Java mod.
constexpr std::array<char const*, 8> kDjemNoteNames{{"C#", "C#", "F", "Bb", "C#", "C", "F", "F"}};

char const* noteNameFor(InstrumentDef const& def, int cell) {
    if (cell < 0 || cell >= cellsOf(def)) {
        return "";
    }
    if (usesLayout(def, 1) && cell < static_cast<int>(kDjemNoteNames.size())) {
        return kDjemNoteNames[static_cast<size_t>(cell)];
    }
    if (usesLayout(def, 2) && cell < static_cast<int>(kGloriousNoteNames.size())) {
        return kGloriousNoteNames[static_cast<size_t>(cell)];
    }
    int const row = rowForCell(def, cell);
    if (row < 0 || row >= def.rows) {
        return "";
    }
    return kNoteNames[static_cast<size_t>(def.rows - 1 - row)];
}

int cellForPoint(InstrumentDef const& def, float x, float y, float gridX, float gridY, float cellW, float cellH) {
    if (cellW <= 0.f || cellH <= 0.f) {
        return -1;
    }
    float const lx = x - gridX;
    float const ly = y - gridY;
    if (lx < 0.f || ly < 0.f) {
        return -1;
    }
    int const col = static_cast<int>(lx / cellW);
    int const row = static_cast<int>(ly / cellH);
    if (col < 0 || col >= visualColsOf(def) || row < 0 || row >= visualRowsOf(def)) {
        return -1;
    }
    return cellAtVisual(def, row, col);
}

} // namespace gi
