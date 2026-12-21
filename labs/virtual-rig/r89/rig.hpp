#pragma once
#include "patchbay/engine.hpp"
#include "instrument.hpp"

namespace views {
using namespace patchbay;
constexpr unsigned players = 6, ports = 26, loop = 96000, maxReceipts = 48;
static_assert(ports < 32 && ports <= maxPorts && players * 8 <= maxRoutes);
enum Action : unsigned { Join = 1, Connect, Cut, Fill, Clear };
enum Role : unsigned { Sender, InstrumentIn, StereoOut, Bus };

// Immutable after boot. The two sides have separate, fixed bank numbers.
// pair links native mono ports. Only a group edit expands this relationship.
struct Jack {
    Id role, slot, bank, pair;
};
struct Rack;
struct Instrument {
    Rack *host;
    Id input, left, right, slot;
    r48::Owners owners[2];
    r48::Piano tones[2];
    uint32_t serial[4];
    uint32_t last;
};
struct Receipt {
    uint32_t offset, source, destination, cable, status, key, value, result;
};
// A compact, read-only view of the last completed block for a physical or browser surface.
// All values are little-endian 32-bit words. routes[from] is a sink bitset.
struct Report {
    uint32_t frameLo, frameHi, revision, connected, cables, attacks, releases, drops;
    uint32_t delivered, muted, keyDown, clips, receipts, skips, highWater, running;
    uint32_t routes[ports], generation[ports], held[players][4], last[players];
};
struct Rack {
    Rack() = default;
    Rack(const Rack &) = delete; // Node callbacks hold pointers into this rack.
    Rack &operator=(const Rack &) = delete;
    Engine engine;
    Jack jack[ports];
    Instrument synth[players];
    Id sources[4], sinks[4];
    Receipt log[maxReceipts];
    uint32_t receipts, attacks, releases, delivered, drops, clips, skips;
    uint32_t cursor, phase;
    bool keyDown, wantKey, prepared;

    bool init();
    Error change(Action action, unsigned from, unsigned to, uint32_t revision);
    Error advance(unsigned frames);
    void report(Report &out) const;
    void silence(bool panic);
    void render(Instrument &s);
    unsigned pairMask(Id from, Id to) const;
    bool available(Id port) const {
        return port < ports && !engine.active().absent[port];
    }
    bool valid(Id from, Id to) const;
};
} // namespace views
