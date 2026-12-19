#pragma once
#include "wire.hpp"

namespace mm {
// Interleaved for the diagnostic USB endpoint only. Never route sync to a speaker.
struct Frame {
    Sample dry, bypass, wet, sync;
};
static_assert(sizeof(Frame) == 8);
using CaptureBlock = Frame[Frames];
constexpr unsigned DmaSlots = 8;
static_assert(DmaSlots > Future + 1 && (DmaSlots & (DmaSlots - 1)) == 0);
inline Sample marker(unsigned slot, unsigned offset, Receipt b, Receipt c) {
    switch (offset) {
    case 0:
        return -2048;
    case 1:
        return Sample(slot + 1);
    case 2:
        return Sample(b.stamp);
    case 3:
        return Sample(c.stamp);
    case 4:
        return Sample(b.on * 16 + b.off);
    case 5:
        return Sample(c.on * 16 + c.off);
    case 6:
        return b.held;
    case 7:
        return c.held;
    default:
        return -int(offset);
    }
}

struct Counts {
    unsigned bad = 0, on = 0, off = 0, held = 0, lateOff = 0, missingOff = 0;
};
inline void prepare(Board role, unsigned slot, unsigned lead, Wire &tx) {
    tx = {};
    if (role == A)
        tx.midi(schedule(slot), slot);
    tx.seal(role, slot, lead);
}

// Each call consumes wire slot k during k+1, producing k+1+lead. On the bench
// only one role runs per device. The two arguments follow cyclic lane order.
struct Node {
    Board role;
    unsigned lead;
    Counts stats;
    Synth synth;
    Track<14> history;
    Track<8> out, direct;
    uint32_t previous = 0;
    void reset(Board id, unsigned ahead) {
        role = id;
        lead = ahead;
        stats = {};
        synth = {};
        std::memset(history.cells, 0, sizeof history.cells);
        std::memset(out.cells, 0, sizeof out.cells);
        std::memset(direct.cells, 0, sizeof direct.cells);
        previous = 0;
    }
    void process(unsigned k, const Wire &first, const Wire &second, Wire &tx, Frame *capture) {
        const unsigned delta = k + 1 - previous;
        previous = k + 1;
        const unsigned target = k + 1 + lead;
        const bool ok1 = first.valid(Board((role + 1) % 3), k, lead);
        const bool ok2 = second.valid(Board((role + 2) % 3), k, lead);
        stats.bad += !ok1 + !ok2;
        tx = {};
        Receipt r;
        out.advance(k + 1, delta);
        if (role == A) {
            direct.advance(k + 1, delta);
            history.advance(k + 1, delta);
            if (ok1)
                first.unpack(1, direct.at(k));
            if (ok2) {
                second.unpack(2, out.at(k));
                second.unpack(1, history.at(k));
            }
            const Receipt b = ok1 ? first.receipt() : Receipt{};
            const Receipt c = ok2 ? second.receipt() : Receipt{};
            if (k >= lead + 1) {
                const auto expected = schedule(k - lead - 1);
                unsigned releases = 0;
                for (unsigned j = 0; j < expected.count; j++)
                    releases += expected.messages[j].release();
                if (releases > b.off)
                    stats.missingOff += releases - b.off;
            }
            if (b.off && b.stamp + lead != k)
                stats.lateOff += b.off;
            for (unsigned i = 0; i < Frames; i++)
                capture[i] = {direct.at(k)[i], out.at(k)[i], history.at(k)[i], marker(k, i, b, c)};
            tx.midi(schedule(target), target);
            r = b;
        } else if (role == B) {
            Batch batch;
            if (ok2 && !second.decode(k, batch)) {
                batch = {};
                ++stats.bad;
            }
            r = synth.apply(k, batch);
            synth.render(out.at(target));
            tx.audio(1, out.at(target));
        } else {
            history.advance(k + 1, delta);
            if (ok2) {
                second.unpack(1, history.at(k));
                r = second.receipt();
            }
            echo(history.at(k), history.at(k - Delay), out.at(target));
            tx.audio(1, out.at(target));
            tx.audio(2, history.at(k));
        }
        stats.on += r.on;
        stats.off += r.off;
        stats.held = r.held;
        tx.seal(role, target, lead, role == A ? Receipt{} : r);
    }
};

// Three independent nodes exchanging complete, packed wire images. On a
// standalone Pico or in WASM the peer boards are simulated.
struct Rig {
    Node nodes[3];
    Wire wire[3][DmaSlots];
    unsigned slot, lead;
    void reset(unsigned ahead) {
        slot = 0;
        lead = ahead;
        for (unsigned id = 0; id < 3; id++) {
            nodes[id].reset(Board(id), ahead);
            for (unsigned k = 0; k <= ahead; k++)
                prepare(Board(id), k, ahead, wire[id][k]);
        }
    }
    void step(Frame *frames) {
        const unsigned i = slot % DmaSlots, j = (slot + lead + 1) % DmaSlots;
        for (unsigned role = 0; role < 3; role++)
            nodes[role].process(slot, wire[(role + 1) % 3][i], wire[(role + 2) % 3][i], wire[role][j],
                                frames);
        ++slot;
    }
};

// Queue-free USB reader over completed slots of the local diagnostic track.
// Single cooperative owner. Pull only whole available packets, then advance
// by the actual number of frames. On overflow lose old data and report it.
struct Capture {
    static constexpr unsigned Capacity = 1024, Prime = 160;
    Frame data[Capacity];
    uint32_t head = 0, tail = 0, under = 0, over = 0;
    bool started = false;
    void reset() {
        head = tail = under = over = 0;
        started = false;
    }
    unsigned size() const { return head - tail; }
    Frame *output() { return data + (head & (Capacity - 1)); }
    void publish() {
        head += Frames;
        if (size() > Capacity) {
            ++over;
            tail = head - Prime;
            started = false;
        }
    }
    unsigned pull(Frame *dst, bool done = false, bool fixed = false) {
        if (!started && size() >= Prime)
            started = true;
        const unsigned n = fixed ? 48 : size() > Prime + 48 ? 49 : size() < Prime - 48 ? 47 : 48;
        if (done && size() < n) {
            unsigned i = 0;
            while (size())
                dst[i++] = data[(tail++) & (Capacity - 1)];
            while (i < n)
                dst[i++] = {};
            return n;
        }
        if (!started || size() < n) {
            if (started)
                ++under;
            started = false;
            std::memset(dst, 0, 48 * sizeof(Frame));
            return 48;
        }
        for (unsigned i = 0; i < n; ++i)
            dst[i] = data[(tail + i) & (Capacity - 1)];
        tail += n;
        return n;
    }
};
} // namespace mm
