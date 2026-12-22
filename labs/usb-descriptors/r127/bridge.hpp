#pragma once
// Shared R127 component. One owner. Protect ONLY the two FIFO accesses
// against the native audio transfer interrupt when used on Pico.
#include <new>
#include "adapter.hpp"
#include "control.hpp"
#include "drift.hpp"

namespace r127 {
using namespace r120;
constexpr uint32_t nominal = Frames << 16;
constexpr Role other(Role here) {
    return here == Role::A ? Role::C : Role::A;
}
constexpr uint8_t aliasFor(Role here) {
    return here == Role::A ? 0x10 : 0x30;
} // cable zero
constexpr unsigned LeaseUs = 750000;

// Fill follows completed R120 snapshots, never wall time or USB callbacks.
// R120's Elastic is a real 384-frame modulo ring, not an N-1 mask.
struct Lane {
    Elastic fifo{};
    bool open = false, primed = false;
    unsigned packets = 0, frames = 0, shortPackets = 0, longPackets = 0;
    unsigned low = Elastic::Capacity, high = 0, faults = 0, primings = 0;
    int32_t errorQ8 = 0;
    uint32_t feedback = nominal;
    void flush() {
        fifo.flush();
        primed = false;
        feedback = nominal;
        errorQ8 = 0;
    }
    void enable(bool on) {
        flush();
        open = on;
    }
    void fault() {
        ++faults;
        flush();
    }
    void count(unsigned n) {
        ++packets;
        frames += n;
        shortPackets += n < Frames;
        longPackets += n > Frames;
    }
    void observe() {
        if (!primed)
            return;
        if (fifo.size < low)
            low = fifo.size;
        if (fifo.size > high)
            high = fifo.size;
    }
    bool ready() {
        if (!primed && fifo.size >= Elastic::Target) {
            primed = true;
            ++primings;
        }
        observe();
        return primed;
    }
    // Called after a USB OUT transaction. Filter packet phase, then adjust
    // requested host frames per SOF in 16.16 units. Limit slew to ±0.25.
    void receive(const int16_t* src, unsigned n) {
        if (!open)
            return;
        count(n);
        if (n < 47 || n > 49 || !fifo.write(src, n))
            return fault();
        observe();
        if (primed) {
            const int error = int(Elastic::Target + Frames / 2) - int(fifo.size);
            errorQ8 += (error * 256 - errorQ8) / 16;
            feedback = int(nominal) + (errorQ8 > 16384 ? 16384 : errorQ8 < -16384 ? -16384 : errorQ8);
        }
    }
    void playback(Stereo& s) {
        if (!open || !ready()) {
            s = {};
            return;
        }
        if (!fifo.read(s.pcm, Frames))
            fault();
        observe();
    }
    void record(const Stereo& s) {
        if (!open)
            return;
        if (!fifo.write(s.pcm, Frames))
            fault();
        observe();
    }
    unsigned transmit(int16_t* dst) {
        if (!open || !ready()) {
            std::memset(dst, 0, Frames * 4);
            return Frames;
        }
        const unsigned n = fifo.packet(true);
        if (!fifo.read(dst, n))
            fault();
        else
            count(n);
        observe();
        return n;
    }
};

// The source serial is present even in empty Computer batches. A changed
// serial clears the far pedal and voices before any new attack. RawMIDI
// clients are exclusive, so channel-mode messages cannot mute the other PC.
struct Source {
    Burst queue{};
    uint32_t serial = 1, renewed = 0;
    bool joined = false;
    unsigned accepted = 0, retired = 0, rejected = 0;
    void leave() {
        if (!joined)
            return;
        joined = false;
        ++retired;
        if (!++serial)
            ++serial;
        queue.clear();
    }
    void join(uint32_t now) {
        joined = true;
        renewed = now;
    }
    void expire(uint32_t now) {
        if (joined && now - renewed >= LeaseUs)
            leave();
    }
    bool push(Role here, uint8_t offset, uint8_t status, uint8_t a, uint8_t b) {
        if (!joined || status < 0x80 || status >= 0xf0 || a > 127 || b > 127) {
            ++rejected;
            return false;
        }
        uint8_t n = (status & 0xe0) == 0xc0 ? 2 : 3;
        if (!queue.push({offset, aliasFor(here), serial, n, status, a, uint8_t(n == 2 ? 0 : b)})) {
            leave(); // never lose a release and leave a hold behind
            return false;
        }
        ++accepted;
        return true;
    }
    Batch take() {
        auto b = queue.take();
        b.loss = serial;
        return b;
    }
};

// Queue complete MIDI messages. Retry a blocked native IN endpoint.
// A loss fences old pending attacks and reserves the whole queue for recovery.
struct Destination {
    struct Msg {
        uint8_t s, a, b;
    };
    Msg pending[64]{};
    unsigned at = 0, count = 0, used = 0, sent = 0, resets = 0, drops = 0, rejects = 0;
    uint32_t serial = 0;
    unsigned retiring = 0;
    void put(Msg m) { pending[(at + count++) % 64] = m; }
    void release() {
        at = count = 0;
        for (unsigned ch = 0; ch < 16; ++ch)
            if (used & (1u << ch)) {
                put({uint8_t(0xb0 | ch), 64, 0});
                put({uint8_t(0xb0 | ch), 123, 0});
                put({uint8_t(0xb0 | ch), 120, 0});
            }
        retiring = count;
        if (used)
            ++resets;
    }
    void receive(Role peer, const Batch& batch) {
        if (!batch.loss || (serial && int32_t(batch.loss - serial) < 0)) {
            ++rejects;
            return;
        }
        if (serial != batch.loss) {
            if (serial)
                release();
            serial = batch.loss;
        }
        for (unsigned i = 0; i < batch.count; ++i) {
            auto& e = batch.events[i];
            if (e.source != aliasFor(peer) || e.session != serial || e.status >= 0xf0) {
                ++rejects;
                release();
                return;
            }
        }
        if (batch.count + count > 64) {
            ++drops;
            release();
            return;
        }
        for (unsigned i = 0; i < batch.count; ++i) {
            auto& e = batch.events[i];
            put({e.status, e.a, e.b});
        }
    }
    template <class Send> void drain(Send send) {
        while (count && send(pending[at])) {
            // A merely queued note cannot need a release on the PC. Keep
            // channel ownership until all cleanup messages reach USB IN.
            if (retiring) {
                if (!--retiring)
                    used = 0;
            } else
                used |= 1u << (pending[at].s & 15);
            ++sent;
            at = (at + 1) % 64;
            --count;
            if (!count)
                at = 0;
        }
    }
};

// Optional onset trial. A short PCM16 rim starts at the exact received
// event offset, including frame 47. The left reference stays untouched.
struct Rim {
    unsigned level = 0, position = 0;
    void play(const Batch& batch, Stereo& s) {
        constexpr int8_t taps[] = {16, -12, 6, 8, -9, 4, -3, 3, 2, -1, 1, -1};
        unsigned next = 0;
        for (unsigned f = 0; f < Frames; f++) {
            while (next < batch.count && batch.events[next].offset == f) {
                auto& e = batch.events[next++];
                if ((e.status & 0xf0) == 0x90 && e.b) {
                    level = 64 + e.b;
                    position = 0;
                }
            }
            if (level) {
                s.pcm[2 * f + 1] = int16_t(int(level) * taps[position++]);
                if (position == sizeof taps)
                    level = 0;
            }
        }
    }
};
struct BridgePort {
    Rim rim{};
    bool onset = false;
    bool trial(Role role, uint32_t run, unsigned mode) {
        if (mode > 5 || !start(role, run, mode == 5 ? Matrix::Left : Matrix(mode)))
            return false;
        onset = mode == 5;
        return true;
    }
    Role here = Role::A;
    Matrix route = Matrix::Straight;
    Plan plan{};
    Gate gate{};
    Source source{};
    Destination dest{};
    Lane out{}, in{};
    unsigned good = 0, bad = 0, wrongMidi = 0;
    bool start(Role role, uint32_t run, Matrix matrix) {
        return start(role, Plan{run, 1, 1, {1, 2, 3}}, matrix);
    }
    bool start(Role role, const Plan& approved, Matrix matrix) {
        if ((role != Role::A && role != Role::C) || !approved.peer(role).valid() ||
            !approved.peer(other(role)).valid() || approved.run <= plan.run ||
            unsigned(matrix) > unsigned(Matrix::Mix) || !gate.muted())
            return false;
        const bool play = out.open, rec = in.open;
        new (this) BridgePort{};
        here = role;
        route = matrix;
        plan = approved;
        out.enable(play);
        in.enable(rec);
        return gate.play(plan);
    }
    void stop() {
        gate.panic();
        rim = {};
        source.leave();
        dest.release();
        in.flush();
        out.flush();
    }
    // Integration hook between the rack's begin and seal calls. Refuse an
    // old plan or occupied slots before taking anything out of the MIDI queue.
    bool putSlots(uint32_t k, Wire& w, const Stereo& s) {
        auto expected = plan.peer(here);
        if (gate.muted() || w.panic() || w.writer() != here || w.number() != k ||
            w.read32(2) != expected.run || w.read32(4) != expected.boot || w.read32(6) != expected.revision ||
            w.read32(12) != expected.epoch || (w.mask() & (Wire::PairMask(Bridge) | (1u << Computer))))
            return false;
        return w.put(Bridge, s) && w.midi(Computer, source.take());
    }
    void encode(uint32_t k, Wire& w, const Stereo& s) {
        w.begin(plan.peer(here), k, gate.muted());
        if (!gate.muted() && !putSlots(k, w, s))
            w.begin(plan.peer(here), k, true);
        w.seal();
    }
    // Called once on the completed peer snapshot. Never feed native IN to OUT.
    bool decode(uint32_t k, const Wire* w, Stereo& capture, bool listening = true) {
        capture = {};
        const Role remote = other(here);
        Input peer(w, plan.peer(remote), k);
        Input absent(nullptr, plan.peer(Role::B), k);
        if (!gate.allow(plan, peer, absent, absent))
            return false;
        Batch b{};
        if (!bridge(here, peer, route, capture, b)) {
            ++bad;
            rim = {};
            dest.release();
            return false;
        }
        ++good;
        if (!b.loss) {
            ++wrongMidi;
            rim = {};
            dest.release();
        } else if (listening) {
            unsigned failed = dest.drops + dest.rejects;
            if (dest.serial != b.loss)
                rim = {};
            dest.receive(remote, b);
            if (onset && failed == dest.drops + dest.rejects)
                rim.play(b, capture);
        } else
            rim = {};
        return true;
    }
};
} // namespace r127
