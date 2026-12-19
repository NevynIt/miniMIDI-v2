#include "spread.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace spread;
static Node nodes[3];
static Wire bus[3][Ring];
struct Result {
    Mix mix;
    std::vector<int16_t> pcm;
};

static Result render(Mode mode, unsigned width, bool glitch = false) {
    // All three DMA lanes are independent. Compare to a fourth, unpacketized
    // renderer with the same score. It never sees the bus or any remote PCM.
    Score plain{};
    plain.routes.width = width;
    Bank single{};
    Result result;
    result.pcm.resize(Slots * Frames);
    for (unsigned b = 0; b < 3; ++b) {
        nodes[b] = {};
        nodes[b].init(b, mode, width);
        for (unsigned k = 0; k < Hop; ++k)
            nodes[b].prime(k, bus[b][k]);
    }
    for (unsigned k = 0; k < Slots; ++k) {
        unsigned idx = k % Ring;
        if (glitch && k == 650)
            bus[1][idx].set(1, 1, 1); // invalidate one checksum
        for (unsigned b = 0; b < 3; ++b) {
            if (b == 2 && mode == Loss && k > Cut)
                continue;
            nodes[b].process(k, bus[(b + 1) % 3][idx], bus[(b + 2) % 3][idx], bus[b][(k + Hop) % Ring],
                             [] { return 0u; });
        }
        auto &a = nodes[0];
        auto out = result.pcm.data() + k * Frames;
        std::copy_n(a.out, Frames, out);
        if (k < Hop)
            continue;
        const unsigned t = k - Hop;
        if (mode == Loss && t == Cut + 1 + Hop)
            plain.routes.retire(2);
        plain.step(t);
        int32_t sum[Frames]{};
        for (unsigned i = 0; i < 3 * width; ++i) {
            if ((mode == Loss && k >= Cut && i % 3 == 2))
                continue;
            int32_t mute[Frames]{};
            single.one(i, plain.routes.slot[i], curve(t), glitch && k == 650 && i % 3 == 1 ? mute : sum);
        }
        for (unsigned j = 0; j < Frames; ++j)
            assert(out[j] == mm::pcm(sum[j]));
        if (t == 740) {
            assert(!plain.routes.slot[0].down() && !plain.routes.slot[1].down());
            assert(plain.routes.slot[2].down());
        }
        if (t == 1360) {
            auto &v = plain.routes.slot[3 % (width * 3)];
            assert(v.id() == plain.ids[width * 3] && v.down());
        }
    }
    auto &a = nodes[0];
    result.mix = a.mix;
    const auto &r = a.score.routes;
    assert(a.mix.attack[0] == 603 * Frames + 1);
    if (mode != Solo)
        assert(a.mix.attack[0] == a.mix.attack[1] && a.mix.attack[1] == a.mix.attack[2]);
    assert(r.stolen == 2 && r.ignored == 1 + (mode == Loss) && r.stranded == (mode == Loss));
    assert(!a.missing[0] && a.missing[1] == glitch && a.missing[2] == (mode == Loss ? Slots - Cut : 0));
    assert(r.peak == width * 3 && r.sustainCount == (mode == Loss ? 4u : 5u));
    for (const auto &v : r.slot)
        assert(!v.tag);
    for (unsigned b = 0; b < 3; ++b) {
        auto &peer = nodes[b];
        if (b == 2 && mode == Loss)
            continue;
        assert(!peer.bank.active && !peer.missing[0]);
        if (mode != Solo)
            assert(peer.bank.attacks == r.on[b] && peer.bank.releases == r.off[b]);
    }
    assert(std::all_of(result.pcm.end() - Frames * 300, result.pcm.end(), [](int16_t s) { return !s; }));
    if (!glitch)
        std::printf("mode=%d width=%u hash=%08x first=%u,%u,%u peak=%u clips=%u cut_step=%u presses=%u "
                    "steals=%u sustained=%u ignored=%u retired=%u on=%u,%u,%u off=%u,%u,%u\n",
                    mode, width, a.mix.digest, a.mix.attack[0], a.mix.attack[1], a.mix.attack[2], a.mix.peak,
                    a.mix.clips, a.mix.jump, r.serial, r.stolen, r.sustainCount, r.ignored, r.stranded,
                    r.on[0], r.on[1], r.on[2], r.off[0], r.off[1], r.off[2]);
    return result;
}
static void wireCheck() {
    Wire w{};
    uint32_t pad, seed = 1;
    for (unsigned t = 0; t < 4096; ++t) {
        for (auto &row : w.data)
            for (unsigned j = 0; j < 2; ++j) {
                seed = 1664525u * seed + 1013904223u;
                row[j] = t ? seed : ~0u;
            }
        assert(checkedSlot(w, pad) == w.check() && !pad);
    }
    seal(w, 1, 700, 17);
    for (unsigned i = 0; i < Frames; i++)
        for (unsigned ch = 0; ch < 16; ch++) {
            w.set(i, ch, w.get(i, ch) ^ 1);
            assert(!valid(w, 1, 700));
            w.set(i, ch, w.get(i, ch) ^ 1);
        }
    assert(valid(w, 1, 700) && !valid(w, 2, 700) && !valid(w, 1, 701));
}
// Two intentionally bad musical choices: put CC74 a slot behind on C,
// and then stack every operator pair in phase at full velocity.
static void limits() {
    Bank clean{}, late{};
    Score score{};
    score.routes.width = 16;
    unsigned errors = 0, maximum = 0;
    for (unsigned t = 0; t < Slots; ++t) {
        score.step(t);
        int32_t a[Frames]{}, b[Frames]{};
        for (unsigned i = 0; i < Voices; ++i) {
            Gate g = score.routes.slot[i];
            clean.one(i, g, curve(t), a);
            late.one(i, g, curve(t && i % 3 == 2 ? t - 1 : t), b);
        }
        for (unsigned j = 0; j < Frames; ++j) {
            const unsigned change = std::abs(mm::pcm(a[j]) - mm::pcm(b[j]));
            errors += change != 0;
            maximum = std::max(maximum, change);
        }
    }
    assert(errors && maximum);
    Score unison{};
    unison.routes.width = 16;
    for (unsigned i = 0; i < Voices; ++i)
        unison.routes.press(62, 127);
    Bank voices{};
    Mix m{};
    for (unsigned t = 0; t < 100; ++t) {
        Wire gates{};
        unison.controls(gates, t);
        int32_t lane[3][Frames]{};
        for (unsigned board = 0; board < 3; ++board)
            voices.render(gates, board, 1, 16, lane[board]);
        Block b{}, c{}, out{};
        for (unsigned j = 0; j < Frames; ++j) {
            assert(lane[1][j] == lane[0][j] && lane[1][j] == lane[2][j] && std::abs(lane[0][j]) <= 28448);
            b[j] = lane[1][j];
            c[j] = lane[2][j];
        }
        m.sum(lane[0], b, c, out);
    }
    assert(m.clips);
    std::printf(
        "C one slot late on CC74: %u changed frames, largest error %u. 48-way unison clipped %u/3200.\n",
        errors, maximum, unsigned(m.clips));
}
int main(int argc, char **argv) {
    wireCheck();
    if (argc == 4) {
        const auto mode = std::atoi(argv[1]), width = std::atoi(argv[2]);
        assert(mode >= 0 && mode <= 2 && width >= 1 && width <= 16);
        auto reference = render(Mode(mode), width);
        auto fp = std::fopen(argv[3], "wb");
        if (!fp)
            return 1;
        size_t n = (Slots - 600) * Frames;
        bool ok = std::fwrite(reference.pcm.data() + 600 * Frames, 2, n, fp) == n;
        return std::fclose(fp) || !ok;
    }
    limits();
    for (unsigned width = 1; width <= PerLane; ++width) {
        auto solo = render(Solo, width), split = render(Split, width);
        assert(solo.pcm == split.pcm);
        auto loss = render(Loss, width);
        assert(std::equal(solo.pcm.begin(), solo.pcm.begin() + Cut * Frames, loss.pcm.begin()));
        assert(solo.pcm[Cut * Frames] != loss.pcm[Cut * Frames]);
        auto shortGap = render(Split, width, true);
        unsigned differences = 0;
        for (unsigned i = 0; i < solo.pcm.size(); ++i)
            if (solo.pcm[i] != shortGap.pcm[i]) {
                assert(i / Frames == 650);
                differences++;
            }
        assert(differences);
    }
    // A check on the final, signed, saturating sum independent of voice gain.
    Mix m;
    Block dst{};
    int32_t local[Frames]{20000, -20000};
    Block b{21000, -21000}, c{-15000};
    m.sum(local, b, c, dst);
    assert(dst[0] == 26000 && dst[1] == -32768 && m.clips == 1);
    std::printf("Exact, %u frames per run. Node %zu, Bank %zu, Score %zu, Wire %zu bytes.\n", Slots * Frames,
                sizeof(Node), sizeof(Bank), sizeof(Score), sizeof(Wire));
}
