#include "peer.hpp"
using namespace rehearsal;
static Peer peer{};
#ifdef __wasm__
#define EXPOSE(name) __attribute__((export_name(#name)))
#else
#define EXPOSE(name)
#endif
extern "C" {
EXPOSE(start) void start(unsigned role, unsigned lead, unsigned mode, unsigned tabs, unsigned queue, unsigned block) {
    peer.start(Board(role), lead, Fault(mode), tabs, queue, block);
}
EXPOSE(prime) void prime(unsigned k) { peer.prime(k); }
EXPOSE(step) bool step(unsigned k) { return peer.step(k); }
#define FIELD(name, type, value) EXPOSE(name) type name() { return value; }
FIELD(inputs, Wire *, peer.rx)
FIELD(output, Wire *, &peer.tx)
FIELD(capture, Frame *, peer.taps)
FIELD(selected, Sample *, peer.selected)
FIELD(messages, Midi *, peer.applied.messages)
FIELD(count, unsigned, peer.applied.count)
FIELD(held, unsigned, peer.node.stats.held)
FIELD(rejected, unsigned, peer.rejected)
FIELD(assigned, unsigned, peer.assigned)
FIELD(dry, unsigned, peer.dry)
FIELD(late, unsigned, peer.late)
FIELD(service, unsigned, peer.service)
FIELD(lag, unsigned, peer.lag)
FIELD(stateBytes, unsigned, sizeof(Peer))
FIELD(captureBytes, unsigned, sizeof(Capture))
FIELD(cutSlot, unsigned, Cut)
FIELD(grantSlot, unsigned, Grant)
FIELD(returnSlot, unsigned, Return)
FIELD(wetSlot, unsigned, Wet)
FIELD(fixtureSlots, unsigned, Slots)
}
static_assert(sizeof(Midi) == 4 && Frames == 32 && DmaSlots == 8);
