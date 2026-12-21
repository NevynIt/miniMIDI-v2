// Two minutes of digital frames, in memory. All four octave voices receive
// an off/on pair every block. Simulate sporadic corrupt returns at all 16
// DMA offsets. The source remains available and neither worker rewinds.
#include "concert.hpp"
#include <cassert>
#include <cstdio>

using namespace r119;
static Station<Role::B> bravo;
static Station<Role::C> charlie;
static r120::Ring lines[3];
static r117::Rack rack(testBoots);
static Alpha alpha;
static r120::Plan plan;
static constexpr unsigned stopAt = r120::MaxBlocks - 400;
static int dry(int sample) {
    if (sample < 0 || sample >= int(stopAt * 96))
        return 0;
    return int((unsigned(sample) * 4523u + 1983u) & 0x3fff) - 8192;
}
static void source(unsigned k) {
    Wire a;
    a.begin(plan.peer(Role::A), k);
    Stereo dryPair;
    for (unsigned n = 0; n < 96; n++)
        dryPair.pcm[n] = int16_t(dry(k * 96 + n));
    r120::Batch notes;
    if (k <= stopAt) {
        for (unsigned j = 0; j < 4; j++) {
            const auto key = uint8_t(62 + j * 3);
            assert(notes.append({0, 1, 1, 3, 0x80, key, 0}));
            if (k < stopAt)
                assert(notes.append({0, 1, 1, 3, 0x90, key, 127}));
        }
    }
    assert(alpha.publish(rack.read(), plan, k, dryPair, notes, a));
    a.seal();
    lines[0].write(k, a);
}
int main() {
    auto p = settings(1);
    assert(fixedCue(rack, {1, 1, 1, testBoots, p}));
    plan = r117::lanes::transport(rack.read(), 55, 1);
    bravo.begin(plan.run, p);
    charlie.begin(plan.run, p);
    r120::Gate gate;
    assert(gate.play(plan));
    Wire a, b, c, tx;
    Output out;
    for (unsigned k = 0; k < Hop; k++) {
        source(k);
        bravo.prime(k, tx);
        lines[1].write(k, tx);
        charlie.prime(k, tx);
        lines[2].write(k, tx);
    }
    unsigned damagedB = 0, damagedC = 0;
    uint32_t digest = 2166136261u;
    int16_t oneBlock[96]{};
    for (unsigned k = 0; k < r120::MaxBlocks; k++) {
        lines[0].read(k, a);
        lines[1].read(k, b);
        lines[2].read(k, c);
        bravo.step(k, &a, &b, &c, &tx);
        lines[1].write(k + Hop, tx);
        charlie.step(k, &a, &b, &c, &tx);
        lines[2].write(k + Hop, tx);
        const bool badB = k >= 16000 && k < 16016, badC = k >= 64000 && k < 64016;
        if (badB)
            b.data[1] ^= 1;
        if (badC)
            c.data[1] ^= 1;
        Input ia(&a, plan.peer(Role::A), k), ib(&b, plan.peer(Role::B), k), ic(&c, plan.peer(Role::C), k);
        assert(gate.allow(plan, ia, ib, ic));
        assert(ia.ok() && ib.ok() != badB && ic.ok() != badC);
        alpha.receive(rack, plan, k, ib, ic, out);
        source(k + Hop);
        assert(!out.report.mainClips && !out.report.printClips);
        if (k < Hop + 1)
            continue;
        assert(out.dryValid);
        assert(out.report.missing == unsigned(2 * badB + 4 * badC));
        damagedB += badB;
        damagedC += badC;
        for (int i = 0; i < 96; i++) {
            int n = (k - Hop) * 96 + i;
            int fromA = dry(n);
            int room = r117::gain(dry(n - 18000), p.send) / 2 + r117::gain(dry((n ^ 1) - 36000), p.send) / 4;
            if (k == Hop + 1)
                oneBlock[i] = out.bravo.pcm[i];
            if (k < stopAt + Hop)
                assert(out.bravo.pcm[i] == (badB ? 0 : oneBlock[i]));
            assert(out.charlie.pcm[i] == (badC ? 0 : room));
            int sum = fromA + r117::gain(out.bravo.pcm[i], p.voice) + r117::gain(out.charlie.pcm[i], p.wet);
            assert(out.dry.pcm[i] == fromA && out.main.pcm[i] == sum);
            digest = (digest ^ uint16_t(out.main.pcm[i])) * 16777619u;
        }
    }
    const auto &w = bravo.endpoint.worker;
    assert(w.strikes == stopAt * 4 && !w.steals && !w.active() && !bravo.rejects && !charlie.rejects);
    assert(damagedB == 16 && damagedC == 16 && oneBlock[0] > 0);
    for (auto x : out.main.pcm)
        assert(!x);
    printf("blocks=%u frames=%u strikes=%u corrupt_B=%u corrupt_C=%u steals=%u final_silent=1 hash=%08x\n",
           r120::MaxBlocks, Frames * r120::MaxBlocks, w.strikes, damagedB, damagedC, w.steals, digest);
}
