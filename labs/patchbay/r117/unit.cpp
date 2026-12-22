#include "mix.hpp"
#include "patchbay/engine.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace r117;

namespace {
constexpr Boots boots{{11, 23, 37, 42}};
constexpr Cost ample{32000, 64000, 600, 900, 2, 3};
constexpr Fit fit{{ample, ample, ample, ample}};
Cue make(u8 parts = workers, u32 id = 1, u32 base = 1, u32 when = 100) {
    return {id, base, when, boots, {parts}};
}
Code vote(Rack &r, const Cue &c, u8 bit, Code code = Code::ok, u32 now = 99) {
    return r.ack(bit, respond(c, bit, c.boot.id[index(bit)], code), now);
}
void ready(Rack &r, const Cue &c, u8 skip = 0) {
    assert(r.stage(c, c.when - 15, fit) == Code::waiting);
    for (u8 b : {D, C, B, A})
        if ((r.read().need & b) && !(b & skip))
            assert(vote(r, c, b, Code::ok, c.when - 1) != Code::stale);
    assert(r.read().result == (skip ? Code::waiting : Code::ready));
}
void agreements() {
    unsigned cases = 0;
    for (u8 old = 0; old <= workers; old += 2)
        for (u8 next = 0; next <= workers; next += 2) {
            const u8 need = A | old | next;
            for (u8 offer = 0; offer < 16; offer++) {
                Rack r(boots);
                ready(r, make(old));
                assert(r.begin(100, boots) == Code::applied);
                auto c = make(next, 2, 2, 200);
                c.plan.lr = cross;
                assert(r.stage(c, 101, fit) == Code::waiting);
                assert(r.read().need == need);
                assert(r.stage(make(0, 3, 2, 200), 102, fit) == Code::busy);
                for (u8 b : {B, D, C, A})
                    if (offer & b) {
                        const auto result = vote(r, c, b, Code::ok, 152);
                        assert((result == Code::stale) == !(need & b));
                        assert(vote(r, c, b, Code::ok, 153) == result);
                    }
                assert(r.read().got == (offer & need));
                r.begin(199, boots);
                assert(r.read().revision == 2 && r.read().live.parts == old && r.read().live.lr == straight);
                assert(r.stage(c, 199, fit) == r.read().result);
                const bool all = (need & offer) == need;
                assert(r.begin(200, boots) == (all ? Code::applied : Code::missing));
                auto s = r.read();
                assert(s.fault == (need & ~offer));
                assert(s.live.parts == (all ? next : old) && s.live.lr == (all ? cross : straight));
                assert(s.appliedAt == (all ? 200u : 100u) && s.revision == (all ? 3u : 2u));
                assert(r.stage(c, 201, fit) == s.result);
                assert(r.begin(201, boots) == s.result && r.read().revision == s.revision);
                assert(vote(r, c, A, Code::ok, 201) == Code::stale);
                ++cases;
            }
        }
    std::array<u8, 4> order{A, B, C, D};
    unsigned orders = 0;
    do {
        Rack r(boots);
        auto c = make();
        assert(r.stage(c, 1, fit) == Code::waiting);
        for (unsigned i = 0; i < 4; i++)
            assert(vote(r, c, order[i]) == (i == 3 ? Code::ready : Code::waiting));
        assert(r.begin(100, boots) == Code::applied);
        ++orders;
    } while (std::next_permutation(order.begin(), order.end()));
    assert(cases == 1024 && orders == 24);
    std::printf("Agreements: %u old/new/vote masks, %u orders\n", cases, orders);
}

void faults() {
    auto c = make();
    for (u8 b : {A, B, C, D}) {
        Rack r(boots);
        ready(r, c, b);
        assert(vote(r, c, b, Code::ok, 100) == Code::late);
        assert(r.begin(100, boots) == Code::missing && r.read().fault == b);
        assert(r.begin(101, boots) == Code::missing && r.read().revision == 1);
        r = Rack(boots);
        ready(r, c, b);
        assert(vote(r, c, b, Code::cpu) == Code::refused);
        assert(r.begin(100, boots) == Code::refused && r.read().fault == b);
        r = Rack(boots);
        ready(r, c);
        auto changed = boots;
        changed.id[index(b)]++;
        r.begin(100, changed);
        assert(r.read().revision == 1 && r.read().live.parts == 0 && !r.read().pending());
        r = Rack(boots);
        ready(r, c);
        r.begin(100, boots);
        r.begin(101, changed);
        assert(r.read().eligible == (b == A ? 0 : (workers & ~b)));
        r.begin(102, boots);
        assert(r.read().eligible == (b == A ? 0 : (workers & ~b)));
        // A missing former worker can be left out of the next explicit repair.
        if (b != A) {
            changed.id[index(b)] = 0;
            r.begin(103, changed);
            auto dry = make(0, 2, 2, 130);
            dry.boot = changed;
            ready(r, dry);
            assert(!(r.read().need & b));
            assert(r.begin(130, changed) == Code::applied);
        }
        for (Code reason : {Code::cpu, Code::ram, Code::lanes}) {
            Fit full = fit;
            auto &f = full.board[index(b)];
            if (reason == Code::cpu)
                f.worstUs = 1000;
            if (reason == Code::ram)
                f.usedBytes = f.limitBytes + 1;
            if (reason == Code::lanes)
                f.pairs = 4;
            r = Rack(boots);
            assert(r.stage(c, 1, full) == reason && r.read().fault == b);
            assert(r.begin(100, boots) == reason && r.read().live.parts == 0);
        }
        // Wrong ingress, ID, boot, revision, target or proposal tag may not vote.
        r = Rack(boots);
        ready(r, c, b);
        auto v = respond(c, b, boots.id[index(b)], Code::ok);
        assert(r.ack(b == A ? B : A, v, 98) == Code::stale);
        for (int i = 0; i < 6; i++) {
            auto bad = v;
            if (i == 0)
                bad.id++;
            if (i == 1)
                bad.boot++;
            if (i == 2)
                bad.base++;
            if (i == 3)
                bad.when++;
            if (i == 4)
                bad.alpha++;
            if (i == 5)
                bad.tag++;
            assert(r.ack(b, bad, 99) == Code::stale && r.read().missing() == b);
        }
    }
    Rack r(boots);
    ready(r, c);
    auto other = c;
    other.plan.lr = splitLeft;
    assert(r.stage(other, 96, fit) == Code::conflict);
    assert(r.begin(101, boots) == Code::late && r.read().revision == 1);
    r = Rack(boots);
    assert(r.stage(c, 100, fit) == Code::late);
    assert(r.stage(make(0, 2, 4), 2, fit) == Code::stale);
    other = make(0, 3);
    other.plan.fxFrom = C;
    assert(r.stage(other, 2, fit) == Code::feedback);
    other = make(B, 4);
    other.plan.voice = 255;
    assert(r.stage(other, 2, fit) == Code::invalid);
    other = make(B, 5);
    other.boot.id[1]++;
    assert(r.stage(other, 2, fit) == Code::reboot);
    auto missing = boots;
    missing.id[2] = 0;
    r = Rack(missing);
    assert(r.stage(c, 1, fit) == Code::unavailable);
    r = Rack(boots);
    ready(r, make(B));
    assert(r.begin(100, missing) == Code::applied); // absent C is irrelevant
    r = Rack(boots);
    ready(r, c);
    r.panic();
    r.begin(100, boots);
    assert(r.muted() && r.read().revision == 1 && r.stage(c, 101, fit) == Code::panic);
    auto next = boots;
    next.id[0]++;
    assert(r.begin(101, next) == Code::panic && r.muted());
    assert(r.read().boot.id[0] == next.id[0] && !r.read().eligible);
    c.boot = next;
    c.when = 130;
    assert(r.stage(c, 102, fit) == Code::panic);
    r.resume();
    assert(!r.muted() && !r.read().pending());
    assert(r.stage(c, 103, fit) == Code::waiting);
}
template <class T, size_t N> void roundtrip(const T &source) {
    u8 p[N], q[N];
    T copy{};
    wire::encode(p, source);
    assert(wire::decode(p, N, copy));
    wire::encode(q, copy);
    assert(!std::memcmp(p, q, N));
    for (unsigned n = 0; n < N; n++)
        assert(!wire::decode(p, n, copy));
    assert(!wire::decode(nullptr, N, copy));
    assert(!wire::decode(p, N + 1, copy));
    for (unsigned i = 0; i < N * 8; i++) {
        q[i / 8] ^= 1 << (i % 8);
        assert(!wire::decode(q, N, copy));
        q[i / 8] ^= 1 << (i % 8);
    }
}
void protocol() {
    assert(wire::crc(reinterpret_cast<const u8 *>("123456789"), 9) == 0x29b1);
    auto c = make();
    Rack r(boots);
    ready(r, c);
    roundtrip<Cue, wire::cueBytes>(c);
    roundtrip<Vote, wire::voteBytes>(respond(c, D, boots.id[3], Code::ok));
    roundtrip<State, wire::stateBytes>(r.read());
    r.begin(100, boots);
    roundtrip<State, wire::stateBytes>(r.read());
}
void stereo() {
    namespace pb = patchbay;
    static pb::Engine patch;
    auto input = patch.node(), output = patch.node();
    pb::Id in[2], out[2];
    for (int k = 0; k < 2; k++) {
        in[k] = patch.port(input, pb::Side::source, pb::Kind::audio, "Input");
        out[k] = patch.port(output, pb::Side::sink, pb::Kind::audio, "Print");
    }
    int32_t x[2][frames]{};
    for (unsigned k = 0; k < frames; k++) {
        x[0][k] = k == 0 ? 24000 : int(k) * 187 - 6000;
        x[1][k] = k == 0 ? 22000 : int(k) * -103 + 17;
    }
    for (unsigned mask = 0; mask < 16; mask++) {
        auto &w = patch.edit();
        for (unsigned i = 0; i < 4; i++)
            assert(w.set({in[i % 2], out[i / 2]}, mask & (1u << i)) == pb::Error::ok);
        assert(patch.submit() == pb::Error::ok);
        assert(patch.begin(frames) == pb::Error::ok);
        for (unsigned k = 0; k < 2; k++)
            assert(patch.audio(in[k], x[k], patch.active().generation[in[k]]) == pb::Error::ok);
        assert(patch.run() == pb::Error::ok);
        for (unsigned k = 0; k < frames; k++) {
            int16_t actual[2];
            u16 clips = 0;
            route(mask, x[0][k], x[1][k], actual, clips);
            for (unsigned j = 0; j < 2; j++) {
                int ref = patch.block(out[j]).pcm[k];
                assert(actual[j] == std::clamp(ref, -32768, 32767));
            }
        }
    }
    assert(!patch.stats().dropped);
}
void returns() {
    Rack r(boots);
    ready(r, make());
    r.begin(100, boots);
    int16_t dry[96]{}, samples[96]{}, main[96], print[96], send[96];
    dry[0] = 1107;
    dry[1] = -477;
    samples[0] = 2000;
    Time t{30, 112, 8};
    for (u8 b : {B, C, D}) {
        Stem v{samples, b, boots.id[index(b)], 2, 30, 112, b == D ? 112u : 109u, 8};
        for (int i = -1; i < 9; i++) {
            auto source = v;
            if (i == 0)
                source.boot++;
            if (i == 1)
                source.origin++;
            if (i == 2)
                source.block--;
            if (i == 3)
                source.panicEpoch--;
            if (i == 4)
                source.revision++;
            if (i == 5)
                source.run++;
            if (i == 6)
                source.who = A;
            if (i == 7)
                source.pcm = nullptr;
            if (i == 8)
                source.block++;
            Mix m = mix48(r, t, dry, b == B ? source : Stem{}, b == C ? source : Stem{},
                          b == D ? source : Stem{}, main, print, send);
            assert(m.heard == (i < 0 ? (A | b) : A));
            assert((std::memcmp(main, dry, sizeof dry) != 0) == (i < 0));
            assert(!std::memcmp(main, print, sizeof print) && send[0] == gain(dry[0], 96));
        }
    }
    Stem early{samples, B, 23, 2, 30, 101, 98, 8};
    assert(!accept(r.read(), {30, 101, 8}, early, B));
    r.panic();
    mix48(r, t, dry, {}, {}, {}, main, print, send);
    for (int k = 0; k < 96; k++)
        assert(!main[k] && !print[k] && !send[k]);
}
} // namespace
int main() {
    agreements();
    faults();
    protocol();
    stereo();
    returns();
    std::puts("Passed boot, deadline, lost/repeated/negative votes, resource, reset, protocol, 16 stereo "
              "matrices, stale returns and Panic");
}
