#pragma once
#include "wire.hpp"

namespace r120 {
// Optional queue at a producer or merge, never at every hop. Roll delayed
// records into the next available frame, preserving source and FIFO order.
class Burst {
    Event entries[64]{};
    unsigned head = 0, count = 0, overdue = 0;

  public:
    uint32_t dropped = 0, spilled = 0;
    bool push(Event event) {
        if (count == 64 || !event.valid()) {
            ++dropped;
            return false;
        }
        entries[(head + count++) % 64] = event;
        return true;
    }
    void clear() { head = count = overdue = 0; }
    Batch take() {
        Batch b{};
        b.loss = dropped;
        while (count && b.count < Batch::Capacity) {
            Event e = entries[head];
            if (overdue) {
                --overdue;
                ++spilled;
                e.offset = 0;
            }
            if (b.count && e.offset < b.events[b.count - 1].offset)
                e.offset = b.events[b.count - 1].offset;
            b.append(e);
            head = (head + 1) % 64;
            --count;
        }
        overdue = count;
        return b;
    }
};

// A single bounded datagram. Application grant/ACK, instrumentation or
// parameters. Not an additional audio clock and never a condition for Panic.
struct Message {
    uint8_t opcode, bytes;
    Role destination;
    uint32_t request, apply;
    uint8_t payload[80];
};
inline bool putMessage(Wire &w, const Message &m) {
    if (!m.opcode || m.bytes > sizeof m.payload || unsigned(m.destination) > 3 ||
        (w.mask() & (1u << Control)))
        return false;
    w.set(0, Control, uint16_t(m.opcode << 8 | m.bytes));
    w.set(1, Control, uint16_t(0x100 | unsigned(m.destination)));
    w.put32(2, Control, m.request);
    w.put32(4, Control, m.apply);
    for (unsigned j = 0; j < m.bytes; j += 2)
        w.set(8 + j / 2, Control,
              uint16_t(m.payload[j] << 8 | (j + 1 < m.bytes ? m.payload[j + 1] : 0)));
    w.put32(6, Control, w.check(Control));
    w.mark(1u << Control);
    return true;
}
inline bool getMessage(const Input &in, Role local, Message &m) {
    m = {};
    if (!in.has(Control))
        return false;
    const auto &w = *in.raw();
    const auto start = w.get(0, Control);
    if (w.get(1, Control) != (0x100u | unsigned(local)) || !(start >> 8) ||
        (start & 255) > sizeof m.payload || w.read32(6, Control) != w.check(Control))
        return false;
    m.opcode = uint8_t(start >> 8);
    m.bytes = uint8_t(start);
    m.destination = local;
    m.request = w.read32(2, Control);
    m.apply = w.read32(4, Control);
    for (unsigned i = 0; i < m.bytes; ++i)
        m.payload[i] = uint8_t(w.get(8 + i / 2, Control) >> ((i & 1) ? 0 : 8));
    return true;
}

// The integration supplies the identity of the verified sender. Announcing
// another boot or graph in a data block never self-authorizes that sender.
struct Plan {
    uint32_t run, revision, epoch;
    uint32_t boot[3]; // A, B, C in logical order
    constexpr Peer peer(Role r) const {
        return {r, run, pin(r) ? boot[unsigned(r)] : 0, revision, epoch};
    }
};

// Latch once for the whole graph. Call before reading ANY audio for k.
// Changing the expected epoch requires an explicit higher-level Play.
class Gate {
    bool stopped = true;
    uint32_t run = 0, epoch = 0;

  public:
    bool muted() const { return stopped; }
    void panic() { stopped = true; }
    bool play(const Plan &next) {
        if (!stopped || !next.run || !next.revision ||
            (run && next.run == run && int32_t(next.epoch - epoch) <= 0))
            return false;
        run = next.run;
        epoch = next.epoch;
        stopped = false;
        return true;
    }
    bool allow(const Plan &plan, const Input &a, const Input &b, const Input &c) {
        if (a.result == Result::Panic || b.result == Result::Panic || c.result == Result::Panic ||
            plan.run != run || plan.epoch != epoch)
            panic();
        return !stopped;
    }
};
} // namespace r120
