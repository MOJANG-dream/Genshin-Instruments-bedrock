#include "client/NotePlayer.h"

#ifdef LL_PLAT_C

#include "mod/Config.h"
#include "network/Packets.h"

#include "ll/api/io/Logger.h"
#include "ll/api/mod/NativeMod.h"
#include "ll/api/service/TargetedBedrock.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/sound/SoundEngine.h"
#include "mc/deps/audio/SoundEvent.h"
#include "mc/deps/audio/SoundSystemBase.h"
#include "mc/deps/audio/ServerSoundHandle.h"
#include "mc/deps/core/sound/SoundItem.h"
#include "mc/deps/core/file/Path.h"
#include "mc/deps/core/string/HashedString.h"

#include <chrono>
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
// resource pack. The engine streams the bytes after loadFromMemory returns, so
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
    static std::mutex                                                mutex;
    static std::map<std::string, std::shared_ptr<std::string const>> cache;

    std::lock_guard lock(mutex);
    if (auto it = cache.find(path); it != cache.end()) {
        return it->second;
    }

    std::ifstream                     file{std::filesystem::path{path}, std::ios::binary};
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

::SoundEvent& playerSoundEvent() {
    static ::SoundEvent event;
    static bool         ready = [] {
        event.mCategory = "player";
        return true;
    }();
    (void)ready;
    return event;
}

::SoundSystemBase* soundSystem(SoundEngine& engine) {
    return engine.mSoundSystem.get().get().get();
}

// TACZ-style playback: load the ogg bytes once, then ask the sound system to
// play them, which is the only route that supports a looping note.
uint64 playMemory(std::string const& soundName, float volume, float pitch, int loopCount) {
    auto client = ll::service::bedrock::getClientInstance();
    if (!client) {
        return 0;
    }

    auto  engine = client->getSoundEngine();
    auto* sys    = soundSystem(*engine);
    if (!sys) {
        return 0;
    }
    if (engine->mMuted || !engine->mSoundsReady) {
        return 0;
    }

    if (auto const path = packSoundPath(soundName); !path.empty()) {
        auto const data = oggBytes(path);
        if (data) {
            static std::mutex          loadedMutex;
            static std::map<std::string, bool> loaded;

            ::Core::Path const logical{"genshin/" + soundName};
            std::string const  pathStr = static_cast<std::string const&>(logical);

            bool needLoad = true;
            {
                std::lock_guard lock(loadedMutex);
                if (auto it = loaded.find(pathStr); it != loaded.end()) {
                    needLoad = false;
                }
            }
            if (needLoad) {
                if (!sys->loadFromMemory(logical, data->data(), static_cast<uint64>(data->size()))) {
                    diag("note: loadFromMemory failed for " + pathStr);
                    return 0;
                }
                std::lock_guard lock(loadedMutex);
                loaded.emplace(pathStr, true);
            }

            return sys->playAt(
                logical,
                &playerSoundEvent(),
                pathStr,
                sys->getNewSoundHandle(),
                0.0f,
                0.0f,
                0.0f,
                volume,
                pitch,
                /*is3D=*/false,
                0.0f,
                0.0f,
                /*useLegacyMaxDistance=*/false,
                /*isTTS=*/false,
                std::nullopt,
                loopCount,
                /*volumeBase=*/1.0f
            );
        }
    }
    return 0;
}

// The plain event route: only works when the pack reached the client, but it
// costs nothing to try when the bytes are missing.
uint64 playEvent(std::string const& soundName, float volume, float pitch) {
    auto client = ll::service::bedrock::getClientInstance();
    if (!client) {
        return 0;
    }
    return client->getSoundEngine()->playUI(soundName, volume, pitch);
}

void stopHandle(uint64 handle) {
    if (handle == 0) {
        return;
    }
    auto client = ll::service::bedrock::getClientInstance();
    if (!client) {
        return;
    }
    if (auto* sys = soundSystem(*client->getSoundEngine()); sys) {
        sys->stop(handle);
    }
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
        uint64 const handle = playMemory(name, volume, pitch, 0);
        if (handle == 0) {
            uint64 const fallback = playEvent(name, volume, pitch);
            diag(noteLine(name, volume, pitch, fallback) + " (event fallback)");
        } else {
            diag(noteLine(name, volume, pitch, handle) + " (memory)");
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

namespace {

struct Voice {
    uint64                                handle  = 0;
    bool                                  looping = false;
    std::string                           name;
    float                                 volume = 1.0f;
    float                                 pitch  = 1.0f;
    std::chrono::steady_clock::time_point started;
};

std::mutex           voiceMutex;
std::map<int, Voice> voices;

} // namespace

void pressNote(InstrumentDef const& def, int cell, int transposeOctaves, float volumeScale) {
    auto const& config = modConfig();
    if (!config.playLocally) {
        return;
    }

    releaseNote(cell);

    float const volume = noteVolume(volumeScale);
    auto const  name   = gi::soundNameFor(def, cell, config.useStereo);
    auto const  pitch  = gi::pitchFor(def, cell, transposeOctaves);

    uint64 const handle = playMemory(name, volume, pitch, 0);
    if (handle == 0) {
        return;
    }

    Voice voice;
    voice.handle  = handle;
    voice.name    = name;
    voice.volume  = volume;
    voice.pitch   = pitch;
    voice.started = std::chrono::steady_clock::now();

    std::lock_guard lock(voiceMutex);
    voices[cell] = voice;
}

void holdNote(int cell) {
    // A tap stays a tap: only a key still down after the threshold turns into a
    // sustained (looping) note, which is what the Java screen sounds like.
    constexpr auto kHoldDelay = std::chrono::milliseconds{260};

    std::string name;
    float       volume = 1.0f;
    float       pitch  = 1.0f;
    uint64      previous = 0;
    {
        std::lock_guard lock(voiceMutex);
        auto            it = voices.find(cell);
        if (it == voices.end() || it->second.looping || it->second.handle == 0) {
            return;
        }
        if (std::chrono::steady_clock::now() - it->second.started < kHoldDelay) {
            return;
        }
        it->second.looping = true;
        previous           = it->second.handle;
        it->second.handle  = 0;
        name               = it->second.name;
        volume             = it->second.volume;
        pitch              = it->second.pitch;
    }

    stopHandle(previous);

    if (uint64 const looping = playMemory(name, volume, pitch, -1); looping != 0) {
        std::lock_guard lock(voiceMutex);
        if (auto it = voices.find(cell); it != voices.end() && it->second.looping) {
            it->second.handle = looping;
        } else {
            // The key was released while the loop was starting.
            stopHandle(looping);
        }
    }
}

void releaseNote(int cell) {
    uint64 handle = 0;
    {
        std::lock_guard lock(voiceMutex);
        if (auto it = voices.find(cell); it != voices.end()) {
            handle = it->second.handle;
            voices.erase(it);
        }
    }
    stopHandle(handle);
}

void releaseAllNotes() {
    std::map<int, Voice> pending;
    {
        std::lock_guard lock(voiceMutex);
        pending.swap(voices);
    }
    for (auto const& entry : pending) {
        stopHandle(entry.second.handle);
    }
}

void notifyScreenClosed() {
    net::CloseInstrumentPacket packet;
    packet.sendToServer();
}

} // namespace gi::client

#endif // LL_PLAT_C
