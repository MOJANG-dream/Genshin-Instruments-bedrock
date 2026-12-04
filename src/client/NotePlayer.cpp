#include "client/NotePlayer.h"

#ifdef LL_PLAT_C

#include "mod/Config.h"
#include "network/Packets.h"

#include "ll/api/io/Logger.h"
#include "ll/api/mod/NativeMod.h"
#include "ll/api/service/TargetedBedrock.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/sound/SoundEngine.h"
#include "mc/deps/core/file/Path.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>


namespace gi::client {
namespace {

// Temporary diagnostics (config.enableDebugLog): a note that never starts has to
// show which event name was asked for and what the engine answered.
void diag(std::string_view what) {
    if (auto mod = ll::mod::NativeMod::current()) {
        mod->getLogger().info("[gi] {}", what);
    }
}

std::string noteLine(std::string const& name, float volume, float pitch, uint64 handle) {
    char buffer[64]{};
    std::snprintf(buffer, sizeof(buffer), " (vol %.2f, pitch %.3f, handle %llu)",
                  static_cast<double>(volume), static_cast<double>(pitch),
                  static_cast<unsigned long long>(handle));
    return "note " + name + buffer;
}

float noteVolume(float volumeScale) {
    float volume = modConfig().localVolumeScale * volumeScale;
    if (volume < 0.0f) {
        volume = 0.0f;
    }
    if (volume > 2.0f) {
        volume = 2.0f;
    }
    return volume;
}

// "genshin.<group>.<n>" -> sounds/genshin/<group>/<n>.ogg next to the bundled
// resource pack. The engine streams the bytes after playFromMemory returns, so
// every buffer stays alive for the lifetime of the process.
std::string packSoundPath(std::string const& soundName) {
    auto mod = ll::mod::NativeMod::current();
    if (!mod) {
        return {};
    }

    std::string relative = soundName;
    if (relative.rfind("genshin.", 0) == 0) {
        relative = relative.substr(8); // drop the namespace
    }
    for (auto& ch : relative) {
        if (ch == '.') {
            ch = '/';
        }
    }

    auto const path = mod->getModDir() / "resource_packs" / "genshin_instruments" / "sounds" / "genshin"
                    / (relative + ".ogg");
    return path.string();
}

std::shared_ptr<std::string const> oggBytes(std::string const& path) {
    static std::mutex                                         mutex;
    static std::map<std::string, std::shared_ptr<std::string const>> cache;

    std::lock_guard lock(mutex);
    if (auto it = cache.find(path); it != cache.end()) {
        return it->second;
    }

    std::ifstream file{std::filesystem::path{path}, std::ios::binary};
    std::shared_ptr<std::string const> data;
    if (file) {
        std::string bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        if (!bytes.empty()) {
            data = std::make_shared<std::string const>(std::move(bytes));
        }
    }
    if (!data) {
        diag("note: the ogg is missing at " + path);
    }
    cache.emplace(path, data);
    return data;
}

// The resource pack is only one way to get a sound. playFromMemory hands the ogg
// bytes to the engine directly (this is what TACZ-Bedrock does), so a note is
// audible even when the pack never reaches the client stack.
uint64 playFromPack(SoundEngine& engine, std::string const& soundName, float volume, float pitch) {
    auto const path = packSoundPath(soundName);
    if (path.empty()) {
        return 0;
    }
    auto const data = oggBytes(path);
    if (!data) {
        return 0;
    }
    if (engine.mMuted || !engine.mSoundsReady) {
        return 0;
    }

    ::Core::Path const logical{"genshin/" + soundName};
    return engine.playFromMemory(
        logical,
        data->data(),
        static_cast<uint64>(data->size()),
        /*is3D=*/false,
        0.0f,
        0.0f,
        volume,
        pitch,
        /*useLegacyMaxDistance=*/false,
        /*isTTS=*/false
    );
}

} // namespace

void playNote(InstrumentDef const& def, int cell, int transposeOctaves, float volumeScale) {
    auto const& config = modConfig();
    float const volume = noteVolume(volumeScale);
    auto const  name   = gi::soundNameFor(def, cell, config.useStereo);
    auto const  pitch  = gi::pitchFor(def, cell, transposeOctaves);

    diag(
        "play: " + name + " cell " + std::to_string(cell) + " local=" + (config.playLocally ? "1" : "0")
        + " relay=" + (config.relayToNearby ? "1" : "0")
    );

    if (config.playLocally) {
        auto client = ll::service::bedrock::getClientInstance();
        if (!client) {
            diag("note: no client instance");
        } else {
            auto         engine = client->getSoundEngine();
            uint64 const handle = playFromPack(*engine, name, volume, pitch);
            if (handle == 0) {
                // Fall back to the event route: it only works when the resource
                // pack reached the client, but it costs nothing to try.
                uint64 const fallback = engine->playUI(name, volume, pitch);
                diag(noteLine(name, volume, pitch, fallback) + " (event fallback)");
            } else {
                diag(noteLine(name, volume, pitch, handle) + " (memory)");
            }
        }
    }

    if (config.relayToNearby) {
        net::PlayNotePacket packet;
        packet.mInstrument       = std::string{def.id};
        packet.mCell             = cell;
        packet.mTransposeOctaves = transposeOctaves;
        packet.mVolume           = volume;
        packet.sendToServer();
    }
}

void notifyScreenClosed() {
    net::CloseInstrumentPacket packet;
    packet.sendToServer();
}

} // namespace gi::client

#endif // LL_PLAT_C
