// Client-only instrument screen.
//
// Borrows a vanilla CommonDialogInfoScreen for focus and mouse capture (no form
// id, no server round trip), never lets that dialog paint itself, and draws the
// 3x7 note grid with 2D primitives from BeforeUIRenderEvent. The scene recipe is
// copied from the reference mod's SettingsScreen.cpp (proven on this version of
// LeviLamina); the world keeps rendering behind the panel.
#ifdef LL_PLAT_C

#include "client/InstrumentScreen.h"

#include "client/NotePlayer.h"
#include "instrument/Instruments.h"
#include "mod/Config.h"

#include "ll/api/event/EventBus.h"
#include "ll/api/event/client/ClientExitLevelEvent.h"
#include "ll/api/event/input/KeyInputEvent.h"
#include "ll/api/event/input/MouseInputEvent.h"
#include "ll/api/event/render/UIRenderEvent.h"
#include "ll/api/io/Logger.h"
#include "ll/api/memory/Hook.h"
#include "ll/api/mod/NativeMod.h"
#include "ll/api/service/TargetedBedrock.h"
#include "ll/api/thread/ClientThreadExecutor.h"

#include "mc/client/game/IClientInstance.h"
#include "mc/client/game/IMinecraftGame.h"
#include "mc/client/gui/CaretMeasureData.h"
#include "mc/client/gui/Font.h"
#include "mc/client/gui/FontHandle.h"
#include "mc/client/gui/FontRepository.h"
#include "mc/client/gui/GuiData.h"
#include "mc/client/gui/TextAlignment.h"
#include "mc/client/gui/TextMeasureData.h"
#include "mc/client/gui/screens/AbstractScene.h"
#include "mc/client/gui/screens/SceneFactory.h"
#include "mc/client/gui/screens/ScreenContext.h"
#include "mc/client/gui/screens/ScreenView.h"
#include "mc/client/gui/screens/UIScene.h"
#include "mc/locale/I18n.h"
#include "mc/locale/Localization.h"
#include "mc/client/gui/screens/interfaces/ISceneStack.h"
#include "mc/client/renderer/screen/MinecraftUIRenderContext.h"
#include "mc/deps/core/file/PathView.h"
#include "mc/deps/core/math/Color.h"
#include "mc/deps/core/resource/ResourceFileSystem.h"
#include "mc/deps/core/resource/ResourceLocation.h"
#include "mc/deps/core/string/HashedString.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTextureData.h"
#include "mc/deps/minecraft_renderer/renderer/IsMissingTexture.h"
#include "mc/deps/minecraft_renderer/renderer/TexturePtr.h"
#include "mc/deps/input/MouseAction.h"
#include "mc/deps/input/RectangleArea.h"
#include "mc/deps/minecraft_renderer/objects/FrameRenderObject.h"

// Foreground detection for the "keys go silent after alt-tabbing" fix.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

#include <algorithm>
#include <bitset>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace gi::client {
namespace {

using namespace ll::event;

// --- Diagnostics (temporary, gated by config.enableDebugLog) ----------------
// The screen is unverified on a real client, so every gate that can silently
// swallow the open request reports itself while debugging is on.

void diag(std::string_view what) {
    if (auto mod = ll::mod::NativeMod::current()) {
        mod->getLogger().info("[gi] {}", what);
    }
}

void diagOnce(bool& flag, std::string_view what) {
    if (flag) {
        return;
    }
    flag = true;
    diag(what);
}

// --- Palette and geometry (GUI units) ---------------------------------------

constexpr mce::Color kWhite{1.f, 1.f, 1.f, 1.f};

struct Rgb {
    float r, g, b;
};
constexpr Rgb kPanel{0.10f, 0.11f, 0.13f}, kFrame{0.36f, 0.37f, 0.40f};
constexpr Rgb kText{0.93f, 0.94f, 0.95f}, kDim{0.60f, 0.62f, 0.65f};
constexpr Rgb kAccent{0.42f, 0.76f, 0.30f}, kCellIdle{0.16f, 0.17f, 0.19f};
constexpr Rgb kCellHover{0.25f, 0.27f, 0.31f}, kCellActive{0.30f, 0.56f, 0.23f};
constexpr Rgb kNote{0.80f, 0.82f, 0.86f};

mce::Color color(Rgb c, float a = 1.f) { return {c.r, c.g, c.b, a}; }

constexpr float kCellW = 24.f, kCellH = 24.f, kGap = 4.f;
constexpr float kStrideX = kCellW + kGap, kStrideY = kCellH + kGap;
constexpr float kPad = 10.f, kHeaderH = 28.f, kClefW = 24.f, kFooterH = 18.f;

// The mod speaks the language the game runs in: Chinese when the game locale is
// Chinese, English for every other language (Bedrock falls back to en_US for the
// pack texts the same way). The locale is read once, off the render path: the UI
// must never ask the localization service while a frame is being drawn.
bool gChinese = false;

bool preferChinese() { return gChinese; }

void resolveLanguage() {
    gChinese = false;
    // The localization service is not necessarily populated when the mod is
    // enabled (it loads with the client resources), so never dereference it
    // blindly: a null here used to abort install() and leave the screen with no
    // listeners at all.  getCurrentLanguage() hands out a gsl::not_null, which
    // cannot be spelled as a plain pointer.
    auto const language = getI18n().getCurrentLanguage();
    auto const code     = language->getFullLanguageCode();
    gChinese = code.size() >= 2 && (code[0] == 'z' || code[0] == 'Z') && (code[1] == 'h' || code[1] == 'H');
}

// The grid shape belongs to the instrument (three octaves of keys, or the djem
// djem drum's two rows of four), so the panel is measured per instrument.
// The Java screen scales with the window: the board covers roughly a third of
// the screen width, so every length here is derived from that target instead of
// being fixed at one resolution.
struct Metrics {
    float cellW, cellH, strideX, strideY, clefW, pad, headerH, footerH;
};

Metrics metricsFor(float k) {
    Metrics m{};
    m.cellW   = kCellW * k;
    m.cellH   = kCellH * k;
    m.strideX = m.cellW + kGap * k;
    m.strideY = m.cellH + kGap * k;
    m.clefW   = kClefW * k;
    m.pad     = kPad * k;
    m.headerH = kHeaderH * k;
    m.footerH = kFooterH * k;
    return m;
}

float gridWidthFor(gi::InstrumentDef const& def, Metrics const& m) {
    int const cols = gi::visualColsOf(def);
    return static_cast<float>(cols) * m.cellW + static_cast<float>(cols - 1) * (m.strideX - m.cellW);
}

float gridHeightFor(gi::InstrumentDef const& def, Metrics const& m) {
    int const rows = gi::visualRowsOf(def);
    return static_cast<float>(rows) * m.cellH + static_cast<float>(rows - 1) * (m.strideY - m.cellH);
}

float panelWidthFor(gi::InstrumentDef const& def, Metrics const& m) {
    return gridWidthFor(def, m) + m.clefW + m.pad * 2.f;
}

float panelHeightFor(gi::InstrumentDef const& def, Metrics const& m) {
    return m.headerH + gridHeightFor(def, m) + m.footerH;
}

float gridWidthFor(gi::InstrumentDef const& def) { return gridWidthFor(def, metricsFor(1.f)); }

struct Geometry {
    float   left, top;
    float   panelW, panelH, gridH;
    int     rows, cols;
    Metrics m;
    float   clefX() const { return left + m.pad; }
    float   gridX() const { return left + m.pad + m.clefW; }
    float   gridY() const { return top + m.headerH; }
    float   cellX(int col) const { return gridX() + static_cast<float>(col) * m.strideX; }
    float   cellY(int row) const { return gridY() + static_cast<float>(row) * m.strideY; }
};

Geometry computeGeometry(ScreenView& view, gi::InstrumentDef const& def) {
    auto&               size  = view.mSize;
    Metrics const       base  = metricsFor(1.f);
    float const         baseW = panelWidthFor(def, base);
    float const         baseH = panelHeightFor(def, base);
    float               k     = 1.f;
    if (baseW > 1.f && baseH > 1.f && size->x > 1.f && size->y > 1.f) {
        // Fit both ways: capping only the width let the two-row drums blow up
        // to four times their size and hang off the screen.
        k = std::min(size->x * 0.55f / baseW, size->y * 0.62f / baseH);
        k = std::clamp(k, 1.f, 4.f);
    }
    Metrics const m      = metricsFor(k);
    float const   panelW = panelWidthFor(def, m);
    float const   panelH = panelHeightFor(def, m);
    return {
        (size->x - panelW) / 2.f,
        (size->y - panelH) * (def.percussion ? 0.62f : 0.45f), // drums sit lower, like Java
        panelW,
        panelH,
        gridHeightFor(def, m),
        gi::visualRowsOf(def),
        gi::visualColsOf(def),
        m
    };
}

// --- Shared state ----------------------------------------------------------
// Everything below is guarded by gMutex, like the reference screen: the input
// thread only records, the render thread acts.

std::mutex gMutex;

IClientInstance*               gClient{nullptr};
std::shared_ptr<AbstractScene> gScene;   // borrowed dialog
std::shared_ptr<AbstractScene> gRetired; // stays cancelled while it leaves
thread_local ScreenView*       tRenderView{nullptr};

bool                                  gSeen{false};
bool                                  gClosing{false};
bool                                  gRetiredRendered{false};
std::chrono::steady_clock::time_point gOpenedAt;
std::chrono::steady_clock::time_point gRetiredHardDeadline;

std::string             gInstrumentId{};
int                     gOctave{0}; // session transpose given to open()
std::bitset<64> gPressed{}; // notes held down
int                     gHover{-1}; // cell under the cursor, -1 outside

// Overlay mode (the Java edition look): instead of pushing a scene of our own we
// draw on top of the HUD, so the hotbar, the health bar and the crosshair stay
// visible. The game keeps its own cursor while the HUD screen is up, so the
// pointer position is still read from the absolute mouse events and the camera
// never moves because every event is cancelled while the panel is open.
bool     gOverlay{true};
bool     gOverlayActive{false};
Geometry gOverlayGeo{};           // last drawn geometry, -1 cells mean "outside"
bool     gOverlayGeoValid{false};

// Every press swallowed while open is remembered so its release is swallowed
// too; a key already held when the screen opened still gets its release through
// and cannot stay stuck after the screen closes.
std::bitset<256> gSwallowedDown{};
std::bitset<256> gKeyDown{}; // keys currently held (input repeat filter)

bool  gLeftDown{false};
bool  gCursorValid{false};
float gCursorX{0.f}, gCursorY{0.f};
int   gLastMouseCell{-1}; // suppresses repeats while dragging
float gInvScale{1.f};     // window pixels -> GUI units

bool gShiftHeld{false}, gAltHeld{false};

// Losing the window eats the key-up events, so a key held while the player alt-tabs
// stayed marked as down and its next press was swallowed as a "repeat". The held
// state is dropped both when the game window loses the foreground and when it gets
// it back, which also covers builds that stop rendering while unfocused.
bool gHadFocus{false};

bool gameWindowFocused() {
    HWND const foreground = ::GetForegroundWindow();
    if (!foreground) {
        return false;
    }
    DWORD pid = 0;
    ::GetWindowThreadProcessId(foreground, &pid);
    return pid == ::GetCurrentProcessId();
}

void dropHeldLocked() {
    gKeyDown.reset();
    gSwallowedDown.reset();
    gPressed.reset();
    gHover         = -1;
    gLastMouseCell = -1;
    gLeftDown      = false;
    gCursorValid   = false;
    gShiftHeld     = false;
    gAltHeld       = false;
}

void syncFocusLocked() {
    bool const focused = gameWindowFocused();
    if (!focused || !gHadFocus) {
        dropHeldLocked();
    }
    gHadFocus = focused;
}

// Notes queued by the input thread; the sound engine runs on the render thread.
struct NoteEvent {
    int  cell;
    int  transpose;
    bool down;
};
std::vector<NoteEvent> gNotes;
constexpr size_t       kMaxQueuedNotes = 64;

std::optional<std::pair<float, float>> gPendingClick;

std::thread::id          gClientThreadId{};
std::vector<ListenerPtr> gListeners;

// --- Drawing primitives -----------------------------------------------------

Font& defaultFont(MinecraftUIRenderContext& ctx) {
    auto handle = ctx.mClient.getMinecraftGame_DEPRECATED()
                      .getFontRepository()
                      ->getFontFromFontType("default");
    return *handle.mDefaultFont;
}

void fillRect(MinecraftUIRenderContext& ctx, float x, float y, float w, float h, Rgb rgb, float alpha = 1.f) {
    if (w <= 0 || h <= 0) {
        return;
    }
    // The alpha argument of fillRectangle is ignored by the 26.60 client, so the
    // transparency has to ride on the vertex colour itself.
    ctx.fillRectangle(RectangleArea{x, x + w, y, y + h}, color(rgb, alpha), 1.f);
    ctx.flushImages(kWhite, 1.f, HashedString{"ui_fillColor"});
}

void frameRect(MinecraftUIRenderContext& ctx, float x, float y, float w, float h, Rgb rgb, float alpha = 1.f) {
    fillRect(ctx, x, y, w, 1, rgb, alpha);
    fillRect(ctx, x, y + h - 1, w, 1, rgb, alpha);
    fillRect(ctx, x, y + 1, 1, h - 2, rgb, alpha);
    fillRect(ctx, x + w - 1, y + 1, 1, h - 2, rgb, alpha);
}

void drawLabel(
    MinecraftUIRenderContext& ctx,
    float                     x,
    float                     y,
    float                     w,
    std::string               text,
    Rgb                       rgb,
    ::ui::TextAlignment       align = ::ui::TextAlignment::Left,
    float                     size  = 1.f
) {
    auto&                   font = defaultFont(ctx);
    TextMeasureData const   measure{size, 0.f, false, false, false, align};
    CaretMeasureData const  caret{-1, false};
    ctx.drawText(font, RectangleArea{x, x + w, y, y + 14.f * size}, std::move(text), color(rgb), 1.f, align, measure, caret);
    ctx.flushText(0.f, std::nullopt);
}

// --- State helpers (the *Locked ones require gMutex) ------------------------

bool ownsTopLocked() {
    return gClient && gScene && gClient->getCurrentSceneStack()->getTopScene() == gScene.get();
}

bool isHudScreenLocked() {
    return gClient && gClient->getScreenName().rfind("hud_screen", 0) == 0;
}

// The panel is live either because our borrowed scene is on top, or because the
// overlay mode is drawing straight onto the HUD.
bool isActiveLocked() { return gScene ? ownsTopLocked() : (gOverlayActive && isHudScreenLocked()); }

// Drops everything the input path owns.
void resetInputLocked() {
    releaseAllNotes();
    gPressed.reset();
    gHover         = -1;
    gLastMouseCell = -1;
    gLeftDown      = false;
    gCursorValid   = false;
    gShiftHeld     = false;
    gAltHeld       = false;
    gSwallowedDown.reset();
    gKeyDown.reset();
    gNotes.clear();
    gPendingClick.reset();
}

void clearLocked() {
    gRetired.reset();
    gOverlayActive   = false;
    gOverlayGeoValid = false;
    gScene.reset();
    gClient  = nullptr;
    gSeen    = false;
    gClosing = false;
    resetInputLocked();
}

InstrumentDef const& currentDefLocked() {
    if (auto* def = gi::findInstrument(gInstrumentId)) {
        return *def;
    }
    return gi::instrumentAt(0); // unknown id: first instrument is the fallback
}

// Session transpose plus the held modifier (+1 Shift, -1 Alt, both cancels out).
int liveTransposeLocked() {
    int delta = 0;
    if (gShiftHeld != gAltHeld) {
        delta = gShiftHeld ? 1 : -1;
    }
    return gOctave + delta;
}

std::string transposeTextLocked() {
    int const octaves = liveTransposeLocked();
    if (octaves == 0) {
        return "0";
    }
    return (octaves > 0 ? "+" : "") + std::to_string(octaves) + " oct";
}

void playCellLocked(int cell, int transpose) {
    if (auto* def = gi::findInstrument(gInstrumentId)) {
        playNote(*def, cell, transpose, 1.0f);
    } else {
        playNote(gi::instrumentAt(0), cell, transpose, 1.0f);
    }
}

void pressCellLocked(int cell, int transpose) {
    if (auto* def = gi::findInstrument(gInstrumentId)) {
        pressNote(*def, cell, transpose, 1.0f);
    } else {
        pressNote(gi::instrumentAt(0), cell, transpose, 1.0f);
    }
}

void closeLocked() {
    if (gOverlayActive) {
        gOverlayActive   = false;
        gOverlayGeoValid = false;
        notifyScreenClosed();
        resetInputLocked();
        diag("close: overlay closed");
        return;
    }
    if (!gScene || gClosing) {
        return; // idempotent, or a pop is already in flight
    }
    bool const onTop = ownsTopLocked();
    if (onTop) {
        gClient->getCurrentSceneStack()->schedulePopScreen(1);
        gClosing = true;
    }
    notifyScreenClosed();
    resetInputLocked();
    if (!onTop) {
        clearLocked(); // nobody to pop: the screen was already covered
    }
}

// cellForPoint divides by the sizes it is given, so the gap belongs to the cell
// before it, matching the rects that are drawn.
int cellAtPoint(ScreenView& view, float x, float y) {
    auto const& def = currentDefLocked();
    auto const  geo = computeGeometry(view, def);
    return gi::cellForPoint(def, x, y, geo.gridX(), geo.gridY(), geo.m.strideX, geo.m.strideY);
}

std::pair<float, float> toGuiLocked(float x, float y) {
    float const scale = (gInvScale > 0.f && std::isfinite(gInvScale)) ? gInvScale : 1.f;
    return {x * scale, y * scale};
}

// Applies what the input thread queued: notes play, clicks play, hover follows.
void consumeInputLocked(ScreenView& view) {
    for (auto const& note : gNotes) {
        if (note.down) {
            pressCellLocked(note.cell, note.transpose);
            gPressed.set(static_cast<size_t>(note.cell));
        } else {
            gPressed.reset(static_cast<size_t>(note.cell));
            releaseNote(note.cell);
        }
    }
    gNotes.clear();

    if (auto click = std::exchange(gPendingClick, std::nullopt)) {
        int const cell = cellAtPoint(view, click->first, click->second);
        if (cell >= 0 && cell != gLastMouseCell) {
            playCellLocked(cell, liveTransposeLocked());
        }
        gLastMouseCell = cell; // leaving the grid (-1) re-arms the same cell
    }

    gHover = gCursorValid ? cellAtPoint(view, gCursorX, gCursorY) : -1;
}

// --- Panel ------------------------------------------------------------------

// The Java mod ships its key art as pngs; the resource pack carries them under
// textures/gui/genshinstrument. Drawing them is what makes the screen look like
// the original instead of a plain grid.
std::optional<mce::TexturePtr> uiTexture(MinecraftUIRenderContext& ctx, std::string const& path) {
    for (auto const fileSystem : {ResourceFileSystem::UserPackage, ResourceFileSystem::AppPackage}) {
        auto        texture = ctx.getTexture(ResourceLocation(Core::PathView(path), fileSystem), false);
        auto const& data    = texture.mClientTexture;
        if (data && data->mClientTexture.get() && data->mIsMissingTexture != IsMissingTexture::Yes) {
            return texture;
        }
    }
    return std::nullopt;
}

void drawTexture(
    MinecraftUIRenderContext& ctx,
    mce::TexturePtr const&    texture,
    float                     x,
    float                     y,
    float                     w,
    float                     h,
    float                     alpha
) {
    auto const& data = texture.mClientTexture;
    if (!data || w <= 0.f || h <= 0.f) {
        return;
    }
    auto const& clientTexture = data->mClientTexture.get();
    ctx.drawImage(
        clientTexture,
        glm::vec2{x, y},
        glm::vec2{w, h},
        glm::vec2{0.f, 0.f},
        glm::vec2{1.f, 1.f},
        false
    );
    ctx.flushImages(mce::Color{1.f, 1.f, 1.f, alpha}, 1.f, HashedString{"ui_textured_and_glcolor"});
}

// The note glyphs are painted white in the pack (the Java screen tints them), so
// fade them into the dark note colour here or they vanish on the white key.
void drawTintedTexture(
    MinecraftUIRenderContext& ctx,
    mce::TexturePtr const&    texture,
    float                     x,
    float                     y,
    float                     w,
    float                     h,
    float                     alpha,
    mce::Color const&         tint
) {
    auto const& data = texture.mClientTexture;
    if (!data || w <= 0.f || h <= 0.f) {
        return;
    }
    auto const& clientTexture = data->mClientTexture.get();
    ctx.drawImage(
        clientTexture,
        glm::vec2{x, y},
        glm::vec2{w, h},
        glm::vec2{0.f, 0.f},
        glm::vec2{1.f, 1.f},
        false
    );
    ctx.flushImages(tint, 1.f, HashedString{"ui_textured_and_glcolor"});
}

// Treble on the top row, alto in the middle, bass at the bottom: the order the
// Java screen stacks them in.
std::string clefPathFor(gi::InstrumentDef const& def, int row) {
    if (def.percussion) {
        return {};
    }
    int const   rows = gi::visualRowsOf(def);
    char const* name = "treble";
    if (row >= rows - 1) {
        name = "bass";
    } else if (rows > 2 && row == 1) {
        name = "alto";
    }
    return "textures/gui/genshinstrument/background/clef/" + std::string{name} + ".png";
}

std::string keyArtPath(gi::InstrumentDef const& def, bool active, bool hovered) {
    char const* state = active ? "pressed" : (hovered ? "hovered" : "released");
    return "textures/gui/genshinstrument/instrument/" + std::string{def.id} + "/note/note/" + state + ".png";
}

// fillRectangle drops its alpha argument on this client, so the panel body is
// painted with the pack's 1x1 white texture tinted to the panel colour: a
// textured quad keeps the alpha and lets the world show through.
bool panelFill(MinecraftUIRenderContext& ctx, float x, float y, float w, float h, Rgb rgb, float alpha) {
    // Neither fillRectangle nor a tinted quad keeps its alpha on this client, so
    // the pack ships the panel colour and its transparency baked into a png.
    if (auto panel = uiTexture(ctx, "textures/ui/gi_panel.png")) {
        drawTexture(ctx, *panel, x, y, w, h, 1.f);
        return true;
    }
    auto white = uiTexture(ctx, "textures/ui/gi_white.png");
    if (!white) {
        return false;
    }
    drawTintedTexture(ctx, *white, x, y, w, h, alpha, color(rgb, alpha));
    return true;
}

void renderPanel(MinecraftUIRenderContext& ctx, ScreenView& view) {
    auto const& cfg  = modConfig();
    auto const& def  = currentDefLocked();
    auto const  geo  = computeGeometry(view, def);

    // The plate is optional: this client's UI pipeline paints every quad opaque,
    // so a translucent plate is impossible and a solid one hides the world.
    if (cfg.showPanel) {
        if (!panelFill(ctx, geo.left, geo.top, geo.panelW, geo.panelH, kPanel, 0.62f)) {
            fillRect(ctx, geo.left, geo.top, geo.panelW, geo.panelH, kPanel, 0.62f);
        }
        frameRect(ctx, geo.left, geo.top, geo.panelW, geo.panelH, kFrame);
    }

    // Header: localised instrument name and live transpose on the right.
    bool const        zh    = preferChinese();
    std::string const title = zh ? std::string{def.nameZh} : std::string{def.displayName};
    float const       nameSize = title.size() > 18 ? 0.95f : 1.3f;
    drawLabel(ctx, geo.left, geo.top + 6.f, geo.panelW, title, kText, ::ui::TextAlignment::Center, nameSize);
    drawLabel(ctx, geo.left + geo.panelW - geo.m.pad - 54.f, geo.top + 24.f, 54.f, transposeTextLocked(), kAccent, ::ui::TextAlignment::Right, 0.9f);

    // Rows are octaves and columns are note names, which is the shape of the Java
    // screen: three rows of seven keys with a clef on the left of every row.
    if (cfg.showBackground) {
        for (int row = 0; row < geo.rows; ++row) {
            auto const path = clefPathFor(def, row);
            if (path.empty()) {
                continue;
            }
            if (auto clef = uiTexture(ctx, path)) {
                drawTexture(ctx, *clef, geo.clefX() + 4.f, geo.cellY(row), geo.m.clefW - 8.f, geo.m.cellH, 0.95f);
            }
        }
        if (!def.percussion) {
            if (auto staff = uiTexture(ctx, "textures/gui/genshinstrument/background/staff.png")) {
                for (int row = 0; row < geo.rows; ++row) {
                    drawTexture(
                        ctx,
                        *staff,
                        geo.gridX(),
                        geo.cellY(row),
                        gridWidthFor(def, geo.m),
                        geo.m.cellH,
                        0.9f
                    );
                }
            }
        }
    }

    for (int row = 0; row < geo.rows; ++row) {
        for (int col = 0; col < geo.cols; ++col) {
            int const  cell    = gi::cellAtVisual(def, row, col);
            bool const active  = gPressed.test(static_cast<size_t>(cell));
            bool const hovered = (cell == gHover);

            float const x = geo.cellX(col);
            float const y = geo.cellY(row);
            if (auto art = uiTexture(ctx, keyArtPath(def, active, hovered))) {
                drawTexture(ctx, *art, x, y, geo.m.cellW, geo.m.cellH, 1.f);
                if (hovered && !active) {
                    frameRect(ctx, x, y, geo.m.cellW, geo.m.cellH, kAccent, 0.75f);
                }
            } else {
                fillRect(ctx, x, y, geo.m.cellW, geo.m.cellH, active ? kCellActive : (hovered ? kCellHover : kCellIdle), 0.92f);
                frameRect(ctx, x, y, geo.m.cellW, geo.m.cellH, active ? kAccent : kFrame, active ? 1.f : 0.65f);
            }
        }
    }

    // The note name sits above the key letter, the way the Java key art stacks
    // them inside the white disc.
    for (int row = 0; row < geo.rows; ++row) {
        for (int col = 0; col < geo.cols; ++col) {
            int const  cell   = gi::cellAtVisual(def, row, col);
            bool const active = gPressed.test(static_cast<size_t>(cell));

            float const      x    = geo.cellX(col);
            float const      y    = geo.cellY(row);
            std::string_view note = gi::noteNameFor(def, cell);

            // The Java mod draws the note as a staff position glyph (a..g); the
            // resource pack ships those, so use them and fall back to the letter
            // for the accidentals (C#, Bb) that have no glyph.
            bool drewGlyph = false;
            if (note.size() == 1) {
                char const  lower = static_cast<char>(std::tolower(static_cast<unsigned char>(note[0])));
                std::string path{"textures/gui/genshinstrument/note/label/grid/"};
                path.push_back(lower);
                path += ".png";
                if (auto glyph = uiTexture(ctx, path)) {
                    float const size = geo.m.cellW * 0.62f;
                    drawTintedTexture(
                        ctx,
                        *glyph,
                        x + (geo.m.cellW - size) / 2.f,
                        y + 3.f,
                        size,
                        size,
                        0.9f,
                        color(kNote)
                    );
                    drewGlyph = true;
                }
            }
            if (!drewGlyph) {
                drawLabel(ctx, x, y + 2.f, geo.m.cellW, std::string{note}, active ? kText : kNote, ::ui::TextAlignment::Center, 0.85f);
            }
            if (cfg.showKeyLabels) {
                drawLabel(ctx, x, y + 15.f, geo.m.cellW, std::string{gi::keyLabelFor(def, cell)}, active ? kText : kDim, ::ui::TextAlignment::Center, 0.7f);
            }
        }
    }

    // One footer line, in the language the game runs in.
    float const footerY = geo.gridY() + geo.gridH;
    drawLabel(
        ctx,
        geo.left + geo.m.pad,
        footerY + 4.f,
        geo.panelW - geo.m.pad * 2.f,
        zh ? std::string{"Esc 关闭    Shift/Alt 移调"}
           : std::string{"Esc close   Shift/Alt transpose"},
        kDim,
        ::ui::TextAlignment::Center,
        0.8f
    );
}

// --- Thread dispatch --------------------------------------------------------
// Rendering runs on the client thread, so the render hook records its id; calls
// from anywhere else go through the executor.

void runOnClientThread(std::function<void()> task) {
    std::thread::id clientThread;
    {
        std::lock_guard lock(gMutex);
        clientThread = gClientThreadId;
    }
    if (clientThread != std::thread::id{} && clientThread == std::this_thread::get_id()) {
        task();
        return;
    }
    ll::thread::ClientThreadExecutor::getDefault().execute(std::move(task));
}

// --- Hooks: mark the borrowed scene, keep the world behind it ---------------

LL_TYPE_INSTANCE_HOOK(
    SceneRenderHook,
    HookPriority::Normal,
    UIScene,
    &UIScene::$render,
    void,
    ::ScreenContext& screenContext,
    ::FrameRenderObject const& renderObj
) {
    struct Restore {
        ScreenView* previous;
        ~Restore() { tRenderView = previous; }
    } restore{tRenderView};
    {
        std::lock_guard lock(gMutex);
        static bool loggedAlive = false;
        diagOnce(loggedAlive, "render: $render hook is alive");
        gClientThreadId = std::this_thread::get_id(); // this is the client thread
        if (gRetired.get() == this) {
            gRetiredRendered = true;
        }
        // A scene on its way out must stay cancelled as well, otherwise the
        // borrowed vanilla dialog shows up for a frame while it leaves.
        tRenderView = (gScene.get() == this || gRetired.get() == this) ? mScreenView.get() : nullptr;
        if (gScene.get() == this) {
            static bool loggedRender = false;
            diagOnce(loggedRender, "render: $render reached for the borrowed scene");
        }
    }
    origin(screenContext, renderObj);
}

LL_TYPE_INSTANCE_HOOK(
    SceneExitHook,
    HookPriority::Normal,
    UIScene,
    &UIScene::$onScreenExit,
    void,
    bool                             isPopping,
    bool                             doTransitions,
    std::shared_ptr<::AbstractScene> pushedScene
) {
    bool owned;
    {
        std::lock_guard lock(gMutex);
        owned = gScene.get() == this;
    }
    origin(isPopping, owned ? false : doTransitions, std::move(pushedScene));
    if (owned && isPopping) {
        std::lock_guard lock(gMutex);
        // Ownership is given up at once (input and panel stop), but the scene is
        // kept a little longer so its exit still stays unrendered.
        gRetired = std::move(gScene);
        gClient  = nullptr;
        gSeen    = false;
        gClosing = false;
        resetInputLocked();
        gRetiredRendered     = false;
        gRetiredHardDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    }
}

LL_TYPE_INSTANCE_HOOK(SceneBackgroundHook, HookPriority::Normal, UIScene, &UIScene::$renderGameBehind, bool) {
    std::lock_guard lock(gMutex);
    if (gScene.get() == this) {
        return true; // keep drawing the world behind the panel
    }
    return origin();
}

// --- Opening the borrowed scene (client thread) -----------------------------

void openSceneOnClientThread(std::string instrumentId, int transposeOctaves) {
    auto clientInstance = ll::service::bedrock::getClientInstance();
    if (!clientInstance) {
        diag("open: no client instance");
        return;
    }

    // Pushing the scene can run the previous screen's exit hook synchronously;
    // that hook takes gMutex, so the push itself has to happen unlocked.
    std::shared_ptr<::AbstractScene> toPush;

    {
        std::lock_guard lock(gMutex);

        if (!gi::findInstrument(instrumentId)) {
            instrumentId = std::string{gi::instrumentAt(0).id};
        }
        if (gOverlay) {
            std::string screenName = clientInstance->getScreenName();
            if (screenName.rfind("hud_screen", 0) != 0) {
                diag("open: overlay refused, current screen is '" + screenName + "'");
                return;
            }
            if (gOverlayActive) {
                gInstrumentId = std::move(instrumentId);
                gOctave       = transposeOctaves;
                gPressed.reset();
                gNotes.clear();
                diag("open: switched instrument on the overlay panel");
                return;
            }
            resolveLanguage();
            gClient          = &*clientInstance;
            gInstrumentId    = std::move(instrumentId);
            gOctave          = transposeOctaves;
            gOverlayActive   = true;
            gOverlayGeoValid = false;
            resetInputLocked();
            // A reopened panel runs on a fresh sound system: the cached "already
            // loaded" flags then point at one that no longer holds the samples, and
            // every note came back as an invalid handle (0xFFFF...).
            resetSamples();
            diag("open: overlay panel on the HUD");
            return;
        }

        if (gScene) {
            if (gClosing) {
                diag("open: a pop is already in flight");
                return; // a pop is already in flight, do not revive that scene
            }
            // Already open: behave as an instrument switch and keep the scene.
            gInstrumentId = std::move(instrumentId);
            gOctave       = transposeOctaves;
            gPressed.reset();
            gNotes.clear();
            diag("open: switched instrument on the open screen");
            return;
        }

        // Only stack on the HUD or the chat screen, never on another screen.
        std::string screenName = clientInstance->getScreenName();
        if (screenName.rfind("hud_screen", 0) != 0 && screenName != "chat_screen") {
            diag("open: refused, current screen is '" + screenName + "'");
            return;
        }

        // The client is fully up at this point, so the localization service can
        // be read safely.
        resolveLanguage();
        diag(gChinese ? "open: language = zh" : "open: language = en");

        auto scene = clientInstance->getSceneFactory().createCommonDialogInfoScreen("Instrument", "");
        if (!scene) {
            diag("open: createCommonDialogInfoScreen returned null");
            return;
        }

        gClient       = &*clientInstance;
        gScene        = std::move(scene);
        gInstrumentId = std::move(instrumentId);
        gOctave       = transposeOctaves;
        gSeen         = false;
        gClosing      = false;
        gOpenedAt     = std::chrono::steady_clock::now();
        resetInputLocked();
        resetSamples();
        toPush = gScene;
    }

    clientInstance->getCurrentSceneStack()->pushScreen(std::move(toPush), false);
    diag("open: pushed the borrowed dialog");
}

} // namespace

// --- Public interface -------------------------------------------------------

InstrumentScreen& InstrumentScreen::getInstance() {
    static InstrumentScreen instance;
    return instance;
}

bool InstrumentScreen::install() {
    // The locale is resolved when the screen opens, not here: the localization
    // service is still empty while the mod is being enabled, and touching it at
    // that point used to abort install() before a single listener was added.
    diag("install: begin");

    // hook() returns 0 on success; a failed hook is silent otherwise, and the
    // screen then only shows the borrowed vanilla dialog.
    int const renderHook     = SceneRenderHook::hook();
    int const exitHook       = SceneExitHook::hook();
    int const backgroundHook = SceneBackgroundHook::hook();
    diag("install: hooks render=" + std::to_string(renderHook) + " exit=" + std::to_string(exitHook) +
         " background=" + std::to_string(backgroundHook));

    auto& bus = EventBus::getInstance();
    gListeners.clear();

    // Draw the grid instead of the borrowed dialog.
    gListeners.emplace_back(bus.emplaceListener<BeforeUIRenderEvent>([](BeforeUIRenderEvent& event) {
        std::lock_guard lock(gMutex);
        if (!gScene) {
            return;
        }
        if (tRenderView != &event.screenView()) {
            // Fallback: the $render hook is the reference's way of learning which
            // ScreenView belongs to the borrowed scene. If that hook is not hit on
            // this build, accept the view of the scene that is on top instead of
            // drawing nothing at all.
            bool onTop = false;
            if (gClient) {
                auto const& stack = gClient->getCurrentSceneStack();
                onTop             = stack->getTopScene() == gScene.get();
            }
            if (!onTop) {
                static bool loggedMismatch = false;
                diagOnce(loggedMismatch, "render: BeforeUIRenderEvent without a matching tRenderView");
                return;
            }
            static bool loggedFallback = false;
            diagOnce(loggedFallback, "render: drawing through the top-scene fallback");
        }
        event.cancel();
        static bool loggedDraw = false;
        diagOnce(loggedDraw, "render: drawing the panel");
        gSeen = true;
        if (gClient) {
            gInvScale = gClient->getGuiData()->mInvGuiScale;
        }
        syncFocusLocked();
        consumeInputLocked(event.screenView());
        if (gScene) {
            renderPanel(event.uiRenderContext(), event.screenView());
        }
    }));

    gListeners.emplace_back(bus.emplaceListener<AfterUIRenderEvent>([](AfterUIRenderEvent& event) {
        std::lock_guard lock(gMutex);
        // Drop the retired scene once it stopped rendering, with a hard cap in
        // case it never renders again.
        if (gRetired) {
            if (!gRetiredRendered || std::chrono::steady_clock::now() > gRetiredHardDeadline) {
                gRetired.reset();
            } else {
                gRetiredRendered = false;
            }
        }
        // Hedge while the screen is unverified: if cancelling the vanilla dialog's
        // own render does not take effect on this build, drawing again after
        // everything keeps the panel visible on top of that dialog instead of
        // behind it. Harmless when the cancel does work: the same pixels again.
        if (gScene && ownsTopLocked()) {
            static bool loggedAfterDraw = false;
            diagOnce(loggedAfterDraw, "render: drawing the panel after the vanilla pass");
            if (gClient) {
                gInvScale = gClient->getGuiData()->mInvGuiScale;
            }
            renderPanel(event.uiRenderContext(), event.screenView());
        }
        // Overlay mode: draw on top of the finished HUD pass, which keeps the
        // vanilla HUD visible around the panel.
        if (gOverlayActive && isHudScreenLocked()) {
            static bool loggedOverlay = false;
            diagOnce(loggedOverlay, "render: overlay panel on the HUD");
            if (gClient) {
                gInvScale = gClient->getGuiData()->mInvGuiScale;
            }
            gOverlayGeo      = computeGeometry(event.screenView(), currentDefLocked());
            gOverlayGeoValid = true;
            gSeen            = true;
            syncFocusLocked();
            consumeInputLocked(event.screenView());
            renderPanel(event.uiRenderContext(), event.screenView());
            if (gCursorValid) {
                // The real cursor stays hidden while the HUD screen is up, so
                // draw one of our own or the player cannot see where they point.
                auto& c = event.uiRenderContext();
                fillRect(c, gCursorX - 5.f, gCursorY - 0.5f, 10.f, 1.f, kText, 0.95f);
                fillRect(c, gCursorX - 0.5f, gCursorY - 5.f, 1.f, 10.f, kText, 0.95f);
            }
        }
        // Alive but no longer on top: it can never become usable again.
        if (gScene && &event.uiRenderContext().mClient == gClient && !ownsTopLocked()) {
            if (gSeen || std::chrono::steady_clock::now() - gOpenedAt > std::chrono::seconds(3)) {
                clearLocked();
            }
        }
    }));

    gListeners.emplace_back(bus.emplaceListener<input::MouseInputEvent>([](input::MouseInputEvent& event) {
        std::lock_guard lock(gMutex);
        if (!isActiveLocked()) {
            return;
        }
        int const button   = event.actionButtonId();
        auto const [x, y] = toGuiLocked(static_cast<float>(event.x()), static_cast<float>(event.y()));

        if (button == MouseAction::ActionMove || button == MouseAction::ActionMoveRelative) {
            if (gOverlayActive) {
                // No free cursor on the HUD screen: the absolute position never
                // follows the mouse there, so accumulate the deltas instead.
                float const s = (gInvScale > 0.f && std::isfinite(gInvScale)) ? gInvScale : 1.f;
                if (!gCursorValid && gOverlayGeoValid) {
                    gCursorX = gOverlayGeo.gridX() + gridWidthFor(currentDefLocked()) * 0.5f;
                    gCursorY = gOverlayGeo.gridY() + 8.f;
                }
                gCursorX += static_cast<float>(event.dx()) * s;
                gCursorY += static_cast<float>(event.dy()) * s;
                gCursorValid = true;
                if (gLeftDown) {
                    gPendingClick = std::make_pair(gCursorX, gCursorY);
                }
                event.cancel();
                return;
            }
            gCursorX     = x;
            gCursorY     = y;
            gCursorValid = true;
            if (gLeftDown) {
                gPendingClick = std::make_pair(x, y); // glissando
            }
            return; // never cancel: the game still needs the move to move the cursor
        }
        if (button == MouseAction::ActionWheel) {
            event.cancel(); // no hotbar scrolling through the panel
            return;
        }
        if (event.buttonData() == MouseAction::DataUp) {
            if (button == MouseAction::ActionLeft) {
                gLeftDown      = false;
                gLastMouseCell = -1; // pressing the same cell again must replay it
            }
            return; // let the release through so nothing sticks
        }
        event.cancel();
        if (button == MouseAction::ActionLeft) {
            if (!gOverlayActive) {
                // On the scene path the absolute position is the real cursor.
                gCursorX = x;
                gCursorY = y;
            }
            gCursorValid   = true;
            gLeftDown      = true;
            gLastMouseCell = -1;
            gPendingClick  = std::make_pair(gCursorX, gCursorY);
        }
    }, ::ll::event::EventPriority::Highest));

    gListeners.emplace_back(bus.emplaceListener<input::KeyInputEvent>([](input::KeyInputEvent& event) {
        std::lock_guard lock(gMutex);
        if (!isActiveLocked()) {
            return;
        }
        int const  key     = event.keyCode();
        bool const down    = event.isDown();
        bool const tracked = key >= 0 && key < 256;
        auto const slot    = tracked ? static_cast<size_t>(key) : size_t{0};

        // Modifiers are only tracked, the transpose is applied when a note plays.
        switch (key) {
        case 0x10:
        case 0xA0:
        case 0xA1:
            gShiftHeld = down;
            break;
        case 0x12:
        case 0xA3:
        case 0xA4:
        case 0xA5:
            gAltHeld = down;
            break;
        default:
            break;
        }

        // Windows keeps sending key-down while a key is held; without this filter every repeat
        // started the sample again, which is why a long press sounded like it kept re-playing.
        if (down && tracked) {
            if (gKeyDown.test(slot)) {
                event.cancel();
                return;
            }
            gKeyDown.set(slot);
        }

        int const cell = gi::cellForKeyCode(currentDefLocked(), key);
        if (cell >= 0 && gNotes.size() < kMaxQueuedNotes) {
            gNotes.push_back({cell, liveTransposeLocked(), down});
        }

        if (!down) {
            if (tracked) {
                gKeyDown.reset(slot);
            }
            if (tracked && gSwallowedDown.test(slot)) {
                gSwallowedDown.reset(slot);
                event.cancel(); // release of a press this screen ate
            }
            return;
        }

        event.cancel(); // the screen owns every press while it is open
        if (tracked) {
            gSwallowedDown.set(slot);
        }
        if (key == 0x1b) { // Esc
            closeLocked();
        }
    }, ::ll::event::EventPriority::Highest));

    gListeners.emplace_back(bus.emplaceListener<ClientExitLevelEvent>([](ClientExitLevelEvent&) {
        std::lock_guard lock(gMutex);
        clearLocked();
    }));

    diag("install: listeners = " + std::to_string(gListeners.size()));
    return true;
}

void InstrumentScreen::uninstall() {
    {
        std::lock_guard lock(gMutex);
        // The borrowed dialog has to go before the scene hooks come off,
        // otherwise nothing cancels its render and it stays on screen.
        if (gScene && gClient && ownsTopLocked() && !gClosing) {
            gClient->getCurrentSceneStack()->schedulePopScreen(1);
        }
        clearLocked();
    }

    auto& bus = EventBus::getInstance();
    for (auto& listener : gListeners) {
        bus.removeListener(listener);
    }
    gListeners.clear();

    SceneBackgroundHook::unhook();
    SceneExitHook::unhook();
    SceneRenderHook::unhook();

    std::lock_guard lock(gMutex);
    gClientThreadId = std::thread::id{};
}

void InstrumentScreen::open(std::string_view instrumentId, int transposeOctaves) {
    // Copy the view here: the caller's buffer does not outlive this call.
    runOnClientThread([id = std::string{instrumentId}, transposeOctaves] {
        openSceneOnClientThread(std::move(id), transposeOctaves);
    });
}

void InstrumentScreen::close() {
    runOnClientThread([] {
        std::lock_guard lock(gMutex);
        closeLocked();
    });
}

bool InstrumentScreen::isOpen() const {
    std::lock_guard lock(gMutex);
    return gOverlayActive || static_cast<bool>(gScene);
}

std::string InstrumentScreen::instrumentId() const {
    std::lock_guard lock(gMutex);
    return gInstrumentId;
}

InstrumentScreen& instrumentScreen() { return InstrumentScreen::getInstance(); }

} // namespace gi::client

#endif // LL_PLAT_C
