#include "adapter.hpp"
#include "control.hpp"
#include "reverse.hpp"
#include <cassert>
#include <cstdio>

using namespace r120;
namespace {
constexpr Plan p{3, 5, 11, {10, 12, 17}};
constexpr auto alpha = p.peer(Role::A), bravo = p.peer(Role::B), charlie = p.peer(Role::C);
constexpr unsigned k = 641;

void stereo(Wire &wire, Peer from, int l, int r, unsigned offset) {
    wire.begin(from, k);
    Stereo pair{}, distract{};
    for (auto &v : distract.pcm)
        v = 12345;
    pair.pcm[2 * offset] = int16_t(l);
    pair.pcm[2 * offset + 1] = int16_t(r);
    assert(wire.put(Main, distract) && wire.put(Aux, distract) && wire.put(Send, distract));
    assert(wire.put(Bridge, pair));
    Batch events;
    assert(events.append({uint8_t(offset), uint8_t(from.role), from.boot, 3, 0x90, 69, 101}));
    assert(events.append({47, uint8_t(from.role), from.boot, 3, 0x80, 69, 0}));
    assert(wire.midi(Computer, events));
    wire.seal();
}
void routes(const Wire &wire, Peer from, Role to, int l, int r, unsigned offset) {
    Input in(&wire, from, k);
    Batch events;
    Stereo pair;
    for (auto mode : {Matrix::Straight, Matrix::Swap, Matrix::Left, Matrix::Right, Matrix::Mix}) {
        assert(bridge(to, in, mode, pair, events));
        int left = mode == Matrix::Right  ? 0
                   : mode == Matrix::Swap ? r
                   : mode == Matrix::Mix  ? (l + r) / 2
                                          : l;
        int right = mode == Matrix::Left   ? 0
                    : mode == Matrix::Swap ? l
                    : mode == Matrix::Mix  ? (l + r) / 2
                                           : r;
        for (unsigned j = 0; j < Frames; ++j) {
            assert(pair.pcm[2 * j] == (j == offset ? left : 0));
            assert(pair.pcm[2 * j + 1] == (j == offset ? right : 0));
        }
        assert(events.count == 2 && !events.loss);
        for (unsigned j = 0; j < 2; ++j) {
            const auto &ev = events.events[j];
            assert(ev.source == unsigned(from.role) && ev.session == from.boot &&
                   ev.offset == (j ? 47 : offset) && ev.a == 69 && ev.status == (j ? 0x80 : 0x90));
        }
    }
    for (auto wrong : {from.role, Role::B, Role::D}) {
        assert(!bridge(wrong, in, Matrix::Straight, pair, events) && !events.count);
        for (auto v : pair.pcm)
            assert(!v);
    }
}
void duplex() {
    Wire a, b, c;
    stereo(a, alpha, -32768, 32767, 0);
    stereo(c, charlie, 14001, -20004, 47);
    routes(a, alpha, Role::C, -32768, 32767, 0);
    routes(c, charlie, Role::A, 14001, -20004, 47);
    b.begin(bravo, k);
    b.seal();
    for (unsigned channel : {6u, 7u, 11u, 15u}) {
        Wire bad = b;
        bad.set(47, channel, 1);
        bad.seal();
        assert(bad.inspect(bravo, k) == Result::Forbidden);
    }
    // A vanished USB playback channel must not take its independent
    // MIDI release or the C effect with it. Incoming audio is never echoed.
    Batch off{}, events;
    assert(off.append({7, 2, 17, 3, 0x80, 69, 0}));
    Stereo pair{};
    pair.pcm[0] = 599;
    c.begin(charlie, k);
    assert(c.put(Main, pair) && c.midi(Computer, off));
    c.seal();
    Input ci(&c, charlie, k);
    assert(!bridge(Role::A, ci, Matrix::Straight, pair, events));
    assert(events.count == 1 && events.events[0].status == 0x80 && !pair.pcm[0]);
    assert(ci.read(Main, pair) && pair.pcm[0] == 599);
    a.set(6, Computer, 9);
    a.seal();
    assert(bridge(Role::C, Input(&a, alpha, k), Matrix::Straight, pair, events));
    assert(!events.count && pair.pcm[0] == -32768);
    // The restarted Charlie cannot self-authorize. Rebind explicitly, then
    // reject a pre-restart packet even if its sequence is correct.
    auto next = charlie;
    ++next.boot;
    Wire fresh;
    stereo(fresh, next, 12, 130, 13);
    assert(!bridge(Role::A, Input(&fresh, charlie, k), Matrix::Straight, pair, events));
    assert(bridge(Role::A, Input(&fresh, next, k), Matrix::Straight, pair, events));
    assert(!bridge(Role::A, Input(&c, next, k), Matrix::Straight, pair, events));
    assert(!events.count && !pair.pcm[0]);
}

void slice(bool lost) {
    constexpr unsigned first = 57, downbeat = 25001;
    Reverse effect;
    assert(!effect.arm(first, first + 24000 + Hop * Frames - 1));
    assert(effect.arm(first, downbeat));
    Wire a, c;
    Stereo s;
    unsigned heard = 0;
    for (unsigned n = 0; n < 530; ++n) {
        a.begin(alpha, n);
        for (unsigned i = 0; i < Frames; ++i) {
            s.pcm[2 * i] = int16_t(1 + n * Frames + i);
            s.pcm[2 * i + 1] = -111;
        }
        assert(a.put(Aux, s));
        a.seal();
        effect.capture(Input(lost && n == 200 ? nullptr : &a, alpha, n), n);
        c.begin(charlie, n + Hop);
        effect.emit(c);
        c.seal();
        Input(&c, charlie, n + Hop).read(Aux, s);
        for (unsigned j = 0; j < Frames; ++j) {
            unsigned frame = (n + Hop) * Frames + j;
            bool valid = !lost && frame >= downbeat - 12000 && frame < downbeat;
            int value = valid ? int(first + downbeat - frame) : 0;
            assert(s.pcm[2 * j] == value && s.pcm[2 * j + 1] == value);
            heard += valid;
        }
    }
    assert(heard == (lost ? 0 : 12000));
}
} // namespace
int main() {
    duplex();
    slice(false);
    slice(true);
    puts("A<>C 5 stereo routes, session split, independent releases, hard zeros, restart, reverse "
         "OK");
}
