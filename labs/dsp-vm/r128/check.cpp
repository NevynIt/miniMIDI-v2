#include <string>
#include "scene.hpp"
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>
#include <cstring>
using namespace r128;
Scene s;
using Samples = std::vector<int16_t>;
struct Life {
    uint32_t owner = 2166136261u, attack = 2166136261u;
    unsigned held = 0;
    void add(uint32_t &x, uint32_t y) { x = (x ^ y) * 16777619; }
    void inspect() {
        unsigned n = 0;
        for (auto &v : s.m.voice)
            if (v.tr == 2) {
                for (uint32_t x :
                     {uint32_t(v.src), uint32_t(v.key), v.inc, v.phase, uint32_t(v.level), uint32_t(v.filter),
                      uint32_t(v.strike), uint32_t(v.held), uint32_t(v.down)})
                    add(owner, x);
                n += v.held;
            }
        for (unsigned i = 0; i < 4; i++) {
            const auto &v = s.m.attacks.voice(i);
            if (v.id == 8 && v.sample)
                for (uint32_t x : {v.started, v.pos, v.step, v.session, uint32_t(v.slot), uint32_t(v.fade)})
                    add(attack, x);
        }
        held = std::max(n, held);
    }
    bool operator==(const Life &) const = default;
};
struct Run {
    Samples pcm;
    Life life;
    unsigned peak = 0;
    double rms = 0;
};
Run exercise(unsigned mode, bool concert, bool stage, unsigned n, bool hearKit, bool strikes = true,
             FILE *trace = nullptr) {
    assert(s.open(stage, concert));
    s.m.colour.write(preset(Mode(mode)));
    s.m.song.strip[0].mute = !hearKit;
    Run run;
    auto frames = concert ? Full : Hold;
    run.pcm.resize(frames * 2);
    for (unsigned f = 0; f < frames; f += n) {
        s.play(run.pcm.data() + f * 2, n, concert, strikes);
        run.life.inspect();
        if (trace && f % 480 == 0) {
            auto &c = s.m.colour;
            fprintf(trace, "%u,%u,%d,%d,%d,%d,%d\n", f + n - 1, mode, c.kick, c.hat, c.edge, c.kWet, c.hWet);
        }
    }
    double sum = 0;
    for (auto x : run.pcm) {
        sum += double(x) * x;
        run.peak = std::max(run.peak, unsigned(std::abs(int(x))));
    }
    run.rms = std::sqrt(sum / run.pcm.size());
    assert(!s.m.drops && run.peak < 21000 && run.life.held == 3);
    return run;
}
void verify() {
    auto *out = fopen("build-r128/render.csv", "w");
    auto *trace = fopen("build-r128/envelopes.csv", "w");
    assert(out && trace);
    fprintf(out, "piece,bank,mode,crc32,voices,owners,attack,peak,rms,delta_dB,changed,slotsStolen,drops\n");
    fprintf(trace, "frame,mode,kick,hat,edge,kickWet,hatWet\n");
    for (bool concert : {false, true})
        for (bool stage : {false, true})
            for (bool hear : {false, true}) {
                if (concert && !hear)
                    continue;
                auto dry = exercise(0, concert, stage, 48, hear);
                for (unsigned mode = 0; mode < 4; mode++) {
                    auto a = exercise(mode, concert, stage, 48, hear, true,
                                      stage && !concert && !hear ? trace : nullptr);
                    assert(a.life == dry.life);
                    assert(a.pcm == exercise(mode, concert, stage, 64, hear).pcm);
                    auto crc = mmb1::crc32((const uint8_t *)a.pcm.data(), a.pcm.size() * 2);
                    if (concert && !mode)
                        assert(crc == (stage ? 0x374d01d1u : 0xbab5e634u));
                    unsigned changed = 0;
                    for (unsigned i = 0; i < a.pcm.size(); i++)
                        changed += a.pcm[i] != dry.pcm[i];
                    assert(bool(changed) == bool(mode));
                    auto diff = 20 * std::log10(a.rms / dry.rms);
                    assert(std::abs(diff) < 0.1);
                    fprintf(out, "%s,%s,%u,%08x,%u,%08x,%08x,%u,%.3f,%+.3f,%u,%u,%u\n",
                            concert ? "R99"
                            : hear  ? "chord"
                                    : "reed",
                            stage ? "stage" : "flash", mode, crc, a.life.held, a.life.owner, a.life.attack,
                            a.peak, a.rms, diff, changed, s.m.attacks.steals, s.m.drops);
                    if (!concert) {
                        assert(!memcmp(a.pcm.data(), dry.pcm.data(), (28 + 1152) * 4));
                        if (!hear && stage) {
                            auto file =
                                fopen(("build-r128/mode" + std::to_string(mode) + ".pcm").c_str(), "wb");
                            assert(file && fwrite(a.pcm.data(), 2, a.pcm.size(), file) == a.pcm.size() &&
                                   !fclose(file));
                        }
                    }
                }
            }
    assert(!fclose(out) && !fclose(trace));
    auto a = exercise(0, false, true, 48, false, false);
    assert(a.pcm == exercise(3, false, true, 48, false, false).pcm);
}
void controls() {
    Colour c;
    c.write(-99, 511);
    assert(c.target.kick == 0 && c.target.hat == 127);
    c.pad(Kick, 79);
    c.pad(Dry, 0);
    assert(c.target.kick == 79 && !c.target.hat);
    c.write(120, 12);
    for (unsigned j = 0; j < 6000; j++) {
        c.listen(32767, (j & 1) ? 32767 : -32767);
        assert(c.kWet <= 1016 && c.hWet <= 1016 && c.edge <= 4096);
    }
    c.write(0, 0);
    for (int k = 0; k < 127; k++)
        c.listen(0, 0);
    assert(!c.engaged() && !c.kWet && !c.hWet);
    assert(s.open(true));
    s.m.song.strip[2].mute = true;
    Peer delta;
    for (unsigned k = 0; k < 2000; k++) {
        int16_t block[96];
        s.play(block, 48, false);
        delta.push(block);
        if (k < 1999)
            assert(!delta.complete);
    }
    assert(delta.complete);
    auto d = delta.result;
    printf("R126 Meter -> simulated Delta summary kick %u hat %u\n", d.kick, d.hat);
    c.write(d);
    assert(c.target.kick == d.kick && c.target.hat == d.hat);
    c.pad(Hat, 105);
    assert(!c.target.kick && c.target.hat == 105);
}
void extra();
int main() {
    verify();
    controls();
    extra();
    printf("preset %zu B, player %zu B\n", sizeof(Colour), sizeof(live::Music));
}
