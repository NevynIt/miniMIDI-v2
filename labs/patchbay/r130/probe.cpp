#include "rig.hpp"
#include "probe.hpp"
#include <cassert>
#include <cstdio>

using namespace rehearsal;
static Bus bus;
static_assert(difference(-32768, 32767) == 65535 && difference(32767, -32768) == -65535);

static bool silent(const Print &x) {
    for (auto v : x.pair.pcm)
        if (v)
            return false;
    for (auto v : x.solo)
        if (v)
            return false;
    return true;
}

static void trial(unsigned run, Mode mode, Fault fault = Fault::None) {
    assert(bus.begin(run));
    unsigned nonzero[3]{}, refused = 0;
    for (unsigned pos = 0; pos < probe::blocks + 2 * Hop; ++pos) {
        const auto n = pos - 2 * Hop;
        const auto inject = n == 125 ? fault : Fault::None;
        assert(bus.step(probe::source(pos), {}, mode, inject));
        if (n >= probe::blocks)
            continue;
        auto &p = bus.monitor;
        if (inject != Fault::None) {
            assert(bus.status != Status::Ready && silent(p));
            if (inject == Fault::Panic) {
                assert(bus.gate.muted() && bus.rack.muted());
                assert(!bus.gate.play(bus.plan(bus.rack)));
                for (auto v : bus.mix.main.pcm)
                    assert(!v);
                return;
            }
            if (inject == Fault::Frame)
                assert(bus.received == r120::Result::Number);
            if (inject == Fault::Payload)
                assert(bus.status == Status::Slipped);
            if (inject == Fault::OldBoot || inject == Fault::Reboot)
                assert(bus.received == r120::Result::Boot);
        }
        auto expected = probe::source(n);
        assert(!std::memcmp(&expected, &bus.mix.main, sizeof(Stereo)));
        if (fault == Fault::Reboot && n >= 125) {
            // The grant is renewed at 375. No pre-reboot tail is allowed
            // when the first fresh pair arrives three blocks later.
            assert(bus.status == (n < 378 ? Status::Unavailable : Status::Ready));
            assert(silent(p));
            continue;
        } else if (inject != Fault::None) {
            ++refused;
            continue;
        }
        assert(probe::check(n, mode == Mode::Bypass, bus.status, p, bus.mix.main));
        const auto plan = bus.plan(bus.rack);
        const auto k = bus.k - 1;
        Input b(&bus.rx[1], plan.peer(Role::B), k), c(&bus.rx[2], plan.peer(Role::C), k);
        Print down{};
        assert(r130::read(bus.rack, plan, k, b, c, bus.mix, mode, down, 63) == Status::Ready);
        for (unsigned i = 0; i < Frames; ++i) {
            const int l = p.pair.pcm[2 * i], r = p.pair.pcm[2 * i + 1];
            assert(down.solo[i] == (r - l) * 63 / 127);
            nonzero[0] += !!l;
            nonzero[1] += !!r;
            nonzero[2] += !!p.solo[i];
            if (run <= 2 && (l || r))
                std::printf("%s,%u,%u,%u,%u,%d,%d,%d,%d\n", mode == Mode::Bypass ? "bypass" : "echo",
                            n * Frames + i, first + Hop + n, first + 2 * Hop + n, i, l, r, p.solo[i],
                            bus.mix.main.pcm[2 * i]);
        }
    }
    if (fault == Fault::None) {
        assert(nonzero[0] && nonzero[1] && (mode == Mode::Bypass ? !nonzero[2] : !!nonzero[2]));
    } else if (fault != Fault::Reboot)
        assert(refused == 1);
}
static void extremes() {
    int16_t l, r;
    for (int a = -32768; a <= 32767; ++a) {
        for (int h : {-32768, -8191, -1, 0, 1, 8191, 32767}) {
            if (fits(a + h) && fits(a - h)) {
                assert(encode(a, h, l, r) && side(l, r) == h && mono(l, r) == a);
            } else
                assert(!encode(a, h, l, r) && l == 0 && r == 0);
        }
    }
    // A clip or a second owner cannot silently invalidate a null.
    assert(bus.begin(20));
    auto plan = bus.plan(bus.rack);
    Wire aw, cw;
    auto make = [&](int left, int right, int y) {
        aw.begin(plan.peer(Role::A), 114);
        cw.begin(plan.peer(Role::C), 117);
        Stereo m{};
        m.pcm[94] = left;
        m.pcm[95] = right;
        assert(aw.put(r120::Send, m));
        aw.seal();
        m.pcm[94] = y;
        assert(cw.put(r120::Main, m));
        return Input(&aw, plan.peer(Role::A), 114);
    };
    assert(!attach(make(12, 13, 0), cw));
    assert(!attach(make(dryLimit + 1, dryLimit + 1, 0), cw));
    assert(!attach(make(1, 1, 32767), cw));
    assert(!attach(make(-1, -1, -32768), cw));
    assert(!(cw.mask() & Wire::PairMask(r120::Aux)));
    const auto a = make(-10240, -10240, -7680);
    assert(attach(a, cw));
    assert(!attach(a, cw, true));
    assert(int16_t(cw.get(47, 9)) == -17920);
    assert(int16_t(cw.get(47, 2)) == -7680);
    auto rack = r117::Rack(original);
    assert(!approve(rack, 97, true) && rack.read().eligible == 0);
}
int main() {
    std::puts("mode,frame,Ablock,Cblock,offset,L,R,solo,Main");
    trial(1, Mode::Bypass);
    trial(2, Mode::Echo);
    trial(3, Mode::Echo, Fault::Frame);
    trial(4, Mode::Echo, Fault::Payload);
    trial(5, Mode::Echo, Fault::OldBoot);
    trial(6, Mode::Echo, Fault::Reboot);
    trial(7, Mode::Harmony, Fault::NoB);
    trial(8, Mode::Echo, Fault::Panic);
    trial(9, Mode::Echo); // fresh Play after Panic
    extremes();
}
