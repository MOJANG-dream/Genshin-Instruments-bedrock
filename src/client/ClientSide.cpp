#include "client/ClientSide.h"

#ifdef LL_PLAT_C

#include "client/InstrumentScreen.h"
#include "client/NotePlayer.h"
#include "instrument/Instruments.h"
#include "mod/Config.h"
#include "network/Packets.h"

#include "ll/api/event/EventBus.h"
#include "ll/api/event/client/ClientJoinLevelEvent.h"
#include "ll/api/io/Logger.h"
#include "ll/api/mod/NativeMod.h"

#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

namespace gi::client {
namespace {

std::vector<ll::event::ListenerPtr> gListeners;

// Temporary diagnostics (config.enableDebugLog): the key path is the one that
// silently does nothing on a real client, so it reports every press it sees.
void diagKey(std::string_view what) {
    if (auto mod = ll::mod::NativeMod::current()) {
        mod->getLogger().info("[gi] {}", what);
    }
}

std::string hexKey(int key) {
    char buffer[16]{};
    std::snprintf(buffer, sizeof(buffer), "0x%02X", key);
    return buffer;
}

class OpenInstrumentHandler final
: public ll::network::PacketHandlerBase<OpenInstrumentHandler, net::OpenInstrumentPacket> {
public:
    void handlePacket(::NetworkIdentifier const&, ::NetEventCallback&, ::ll::network::PacketSide, net::OpenInstrumentPacket const& packet) const {
        diagKey("open packet: " + packet.mInstrument);
        if (gi::findInstrument(packet.mInstrument) == nullptr) {
            return;
        }
        // InstrumentScreen::open forwards to the client thread by itself.
        instrumentScreen().open(packet.mInstrument, packet.mTransposeOctaves);
    }
};

void onClientJoinLevel(ll::event::client::ClientJoinLevelEvent&) {
    // A new level means a new sound system: nothing that was loaded before is
    // still there, so the sample cache has to start empty.
    resetSamples();
    // Announce that this client understands the mod's custom packets. Servers
    // only send instrument packets to clients that answered.
    net::HelloPacket hello;
    hello.sendToServer();
}

[[maybe_unused]] OpenInstrumentHandler gOpenInstrumentHandler;

} // namespace

bool installClientSide() {
    auto& bus = ll::event::EventBus::getInstance();

    gListeners.emplace_back(bus.emplaceListener<ll::event::client::ClientJoinLevelEvent>(onClientJoinLevel));

    return instrumentScreen().install();
}

void uninstallClientSide() {
    auto& bus = ll::event::EventBus::getInstance();
    for (auto& listener : gListeners) {
        bus.removeListener(listener);
    }
    gListeners.clear();
    instrumentScreen().uninstall();
}

} // namespace gi::client

#endif // LL_PLAT_C

