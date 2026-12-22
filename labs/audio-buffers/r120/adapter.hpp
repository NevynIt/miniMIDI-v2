#pragma once
#include "wire.hpp"

namespace r120 {
// The rack signal and USB bridge never alias each other. These are adapters
// for caller-owned blocks. Each worker keeps its own voice/tail state.
struct Work {
    uint32_t sourceBlock, targetBlock;
    Stereo send;
    Batch notes;
    bool input, events;
};
inline Work work(const Input &alpha, uint32_t k) {
    Work x{};
    x.sourceBlock = k;
    x.targetBlock = k + Hop;
    if (alpha.number() == k && alpha.raw() && alpha.raw()->writer() == Role::A) {
        x.input = alpha.read(Send, x.send);
        x.events = alpha.read(Notes, x.notes);
    }
    return x;
}

// Worker::process48(const Work&, Stereo&) returns true on publication.
// Missing input calls reset(), even if an old tail still holds samples.
template <class Worker> bool process48(Worker &worker, const Work &x, Wire &tx) {
    bool input = tx.writer() == Role::B ? x.events : tx.writer() == Role::C && x.input;
    if (!input || tx.panic() || x.targetBlock != tx.number() || x.sourceBlock != tx.origin()) {
        worker.reset();
        return false;
    }
    Stereo answer{};
    if (!worker.process48(x, answer))
        return false;
    return tx.put(Main, answer);
}

enum class Matrix : uint8_t { Straight, Swap, Left, Right, Mix };
inline void route(Stereo &s, Matrix m) {
    for (unsigned i = 0; i < Frames; ++i) {
        auto &l = s.pcm[2 * i], &r = s.pcm[2 * i + 1];
        const int16_t old = l;
        switch (m) {
        case Matrix::Straight:
            break;
        case Matrix::Swap:
            l = r;
            r = old;
            break;
        case Matrix::Left:
            r = 0;
            break;
        case Matrix::Right:
            l = 0;
            break;
        case Matrix::Mix:
            l = r = int16_t((int32_t(l) + r) / 2);
            break;
        }
    }
}
inline bool bridge(Role destination, const Input &in, Matrix m, Stereo &s, Batch &events) {
    Role from = destination == Role::A ? Role::C : destination == Role::C ? Role::A : Role::D;
    if (!in.raw() || in.raw()->writer() != from) {
        s = {};
        events = {};
        return false;
    }
    in.read(Computer, events);
    bool valid = in.read(Bridge, s);
    route(s, m);
    return valid;
}
} // namespace r120
