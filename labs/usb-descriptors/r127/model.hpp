#pragma once
#include "bridge.hpp"
#include <algorithm>
#include <cstdint>

namespace r127 {
// Independent digital reference. Every frame has two different signed,
// nonzero values before the selected matrix. No floating-point path.
inline void pattern(Role r, uint32_t i, int16_t* f) {
    auto x = (i + 1) * 2654435761u;
    f[0] = int16_t((r == Role::A ? 1 : -1) * int(1 + ((x >> 16) & 8191)));
    f[1] = int16_t((r == Role::A ? -1 : 1) * int(10001 + ((x >> 3) & 8191)));
}
inline void expect(Matrix m, int16_t* f) {
    const int l = f[0], r = f[1];
    if (m == Matrix::Swap) {
        f[0] = r;
        f[1] = l;
    }
    if (m == Matrix::Left)
        f[1] = 0;
    if (m == Matrix::Right)
        f[0] = 0;
    if (m == Matrix::Mix)
        f[0] = f[1] = int16_t((l + r) / 2);
}

// Each desk sees one FS clock with a different period and phase. A four-SOF
// delayed host integrates 16.16 feedback. Signed jitter cannot invert time.
struct Desk {
    BridgePort p{};
    Wire future[Hop]{};
    uint32_t sent = 0, matched = 0, errors = 0, forbidden = 0, skipped = 0, first = 0, ticks = 0;
    uint32_t feedback[4]{nominal, nominal, nominal, nominal}, phase = 0;
    int64_t next = 0, period = 0;
    int slow = 0, fast = 0;
    void start(Role r, Matrix m, int ppm) {
        p.start(r, 127, m);
        p.in.enable(true);
        p.out.enable(true);
        period = 1000000 + ppm;
        next = r == Role::A ? 230000 : 670000;
        for (unsigned j = 0; j < Hop; ++j)
            p.encode(j, future[j], {});
    }
    void usb(bool correction, int jitter) {
        int16_t v[98]{};
        auto& delayed = feedback[ticks % 4];
        phase += correction ? delayed : nominal;
        const unsigned n = phase >> 16;
        phase &= 65535;
        for (unsigned i = 0; i < n; ++i)
            pattern(p.here, sent++, v + 2 * i);
        p.out.receive(v, n);
        delayed = p.out.feedback;
        slow = std::min(slow, int(delayed) - int(nominal));
        fast = std::max(fast, int(delayed) - int(nominal));
        const auto count = p.in.transmit(v);
        for (unsigned j = 0; j < count; ++j) {
            const auto* f = v + 2 * j;
            if (!matched && !f[0] && !f[1]) {
                ++skipped;
                continue;
            }
            int16_t ref[2];
            pattern(other(p.here), matched, ref);
            expect(p.route, ref);
            errors += f[0] != ref[0] || f[1] != ref[1];
            forbidden += (p.route == Matrix::Left && f[1]) || (p.route == Matrix::Right && f[0]);
            ++matched;
        }
        ++ticks;
        next += period;
        // A delayed completion every 97 frames followed by a shorter interval.
        if (ticks % 97 == 15)
            next += jitter;
        if (ticks % 97 == 16)
            next -= jitter;
    }
    void advance(int64_t t, bool correction, int jitter) {
        while (next < t)
            usb(correction, jitter);
    }
    void step(unsigned k, const Wire& peer) {
        Stereo from{}, to{};
        if (!p.decode(k, &peer, from))
            ++errors;
        p.in.record(from);
        p.out.playback(to);
        p.encode(k + Hop, future[k % Hop], to);
        if (!first && (p.in.faults || p.out.faults))
            first = k + 1;
    }
};
struct Model {
    Desk a{}, c{};
    unsigned elapsed = 0;
    void begin(Matrix m, int ppm) {
        new (this) Model{};
        a.start(Role::A, m, ppm);
        c.start(Role::C, m, -ppm);
    }
    void advance(unsigned ms, bool correction = true, int jitter = 83000) {
        const unsigned end = elapsed + ms;
        while (elapsed < end && !a.first && !c.first) {
            unsigned k = elapsed++;
            const int64_t now = int64_t(k + 1) * 1000000;
            a.advance(now, correction, jitter);
            c.advance(now, correction, jitter);
            const auto prior = a.future[k % Hop];
            a.step(k, c.future[k % Hop]);
            c.step(k, prior);
        }
    }
    void run(Matrix m, int ppm, unsigned ms, bool correction = true, int jitter = 83000) {
        begin(m, ppm);
        advance(ms, correction, jitter);
    }
};
} // namespace r127
