#include "instrument.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
#include <fstream>
using namespace samples;
static Instrument p;
static uint8_t bytes[PageBytes];
static int16_t ramp(unsigned i) { return int16_t((i * 76543u + 123u) % 24000 - 12000); }
static bool fetch() {
    if (!p.request())
        return false;
    auto req = p.cache.request;
    assert(req.offset >= 100 && req.offset + req.size <= 100 + 20000);
    for (unsigned i = 0; i < req.size; i += 2) {
        int16_t x = ramp((req.offset - 100 + i) / 2);
        memcpy(bytes + i, &x, 2);
    }
    assert(!p.cache.supply(bytes, req.size - 1));
    assert(p.cache.supply(bytes, req.size));
    return true;
}
static void tick() {
    for (unsigned i = 0; fetch(); ++i)
        assert(i < 100);
    p.tick();
}
struct Fixture {
    Header h;
    File f;
    Preset program[2];
    Region zone[6];
    char names[12] = "tone.wav";
    Fixture() {
        h = {0x31494d4d, sizeof(*this), 0, 1, 2, 6, 48, offsetof(Fixture, names), {}};
        f = {20100, 0, h.strings};
        program[0] = {0, 0, 0, 5, h.strings};
        program[1] = {0, 1, 5, 1, h.strings};
        for (auto &z : zone) {
            z = {};
            z.offset = 100;
            z.frames = 10000;
            z.rate = 48000;
            z.root = 60;
            z.lo = 48;
            z.hi = 72;
            z.low = 1;
            z.high = 126;
            z.channels = 1;
            z.bits = 16;
            z.gain = 8192;
            z.sustain = 32767;
            z.release = 3;
            z.position = z.length = 1;
        }
        zone[0].high = 63;
        zone[1].low = 64;
        zone[2].low = 100;
        zone[2].cents = 1200;
        zone[3].trigger = 1;
        zone[3].frames = 150;
        zone[4].low = 100;
        zone[4].cents = -1200;
        zone[5].hi = 127;
        zone[5].high = 127;
        zone[5].lo = 0;
    }
    bool load() {
        auto *raw = reinterpret_cast<uint8_t *>(this);
        h.crc = ~update(~0u, raw + 12, sizeof(*this) - 12);
        return p.load(raw, sizeof(*this));
    }
};
static void invalid() {
    Fixture x;
    assert(x.load());
    Index idx;
    auto raw = reinterpret_cast<uint8_t *>(&x);
    assert(!idx.open(raw + 1, sizeof(x) - 1));
    assert(!idx.open(raw, sizeof(x) - 1));
    x.zone[0].offset = 0xffffffff;
    assert(!idx.open(raw, sizeof(x)) && !x.load());
    x.zone[0].offset = 102;
    assert(!x.load());
    x.zone[0].offset = 100;
    x.zone[0].loop = 1;
    x.zone[0].begin = 400;
    x.zone[0].end = 300;
    assert(!x.load());
    x.zone[0].loop = 0;
    x.program[1].count = 2;
    assert(!x.load());
    x.program[1].count = 1;
    strcpy(x.names, "../file");
    assert(!x.load());
}
static void events() {
    Fixture x;
    assert(x.load());
    p.note(47, 64);
    p.note(48, 127);
    assert(!p.active());
    p.note(48, 63);
    assert(p.active() == 1 && p.lastRegion == 0);
    p.midi(144, 72, 64);
    assert(p.active() == 2 && p.lastRegion == 1);
    p.note(60, 100);
    assert(p.active() == 5 && p.voices[3].step == 131072 && p.voices[4].step == 32768);
    p.sustain(true);
    p.off(60);
    assert(!p.stats.releases);
    p.midi(192, 1, 0);
    p.sustain(false);
    assert(p.stats.releases == 3 && p.lastRegion == 3);
    for (int i = 0; i < 5; i++)
        tick();
    assert(p.active() == 2);
    p.midi(176, 120, 0);
    assert(!p.active());
    for (bool whole : {true, false}) {
        assert(x.load());
        p.whole = whole;
        p.limit = 3;
        p.note(60, 100);
        p.note(68, 80);
        assert(p.active() == (whole ? 1 : 3) && p.stats.steals == (whole ? 3 : 1));
    }
    p.whole = true;
    p.limit = 8;
    assert(x.load());
    p.note(60, 40);
    p.sustain(true);
    p.off(60);
    p.select(1);
    p.note(60, 75);
    p.sustain(false);
    assert(p.lastRegion == 3 && p.preset == p.index.programs + 1 && p.keys[60].down);
    p.off(60);

    assert(x.load());
    p.streamKBps = 220;
    p.note(60, 40);
    p.note(61, 40);
    p.note(62, 40);
    assert(p.active() == 2 && p.stats.steals == 1);
    p.note(60, 110);
    assert(p.active() == 3); // Keep the new attack intact even when heavy.
    p.streamKBps = 0;
    x.zone[0].length = x.zone[1].length = 2;
    x.zone[1].position = 2;
    x.zone[1].low = 1;
    assert(x.load());
    p.note(60, 20);
    assert(p.lastRegion == 0);
    p.off(60);
    p.note(60, 20);
    assert(p.lastRegion == 1);
}
static void audio() {
    Fixture x;
    auto &z = x.zone[5];
    z.loop = 3;
    z.begin = 2040;
    z.end = 2064;
    z.rate = 24000;
    assert(x.load());
    p.select(1);
    p.note(60, 64);
    // Scalar reference wraps the next frame before linear interpolation.
    unsigned pos = 0;
    for (unsigned block = 0; block < 90; block++) {
        tick();
        for (unsigned j = 0; j < Block; j++) {
            unsigned frame = pos / 2;
            unsigned next = frame == 2063 ? 2040 : frame + 1;
            int ref = ramp(frame) + (((ramp(next) - ramp(frame)) * int(pos & 1)) >> 1);
            int value = block || j ? ((ref * 32767 >> 15) * 8192 >> 14) : 0;
            assert(value == p.left[j] && value == p.right[j]);
            if (++pos == 2 * 2064)
                pos = 4080;
        }
    }
    assert(!p.stats.starved);
    p.off(60);
    for (int i = 0; i < 4; i++)
        tick();
    assert(!p.active());
    z.loop = 0;
    z.rate = 48000;
    z.frames = 65;
    assert(x.load());
    p.select(1);
    p.note(60, 64);
    tick();
    tick();
    assert(p.left[0] != 0 && p.left[1] == 0 && !p.active());
    assert(x.load());
    p.select(1);
    p.note(60, 64);
    p.tick();
    assert(p.stats.missing == 64 && p.stats.starved == 1);
    tick();
    assert(!p.active());
}
static void unannounced() {
    Fixture x;
    assert(x.load());
    assert(p.cache.prime(p.index, 60, [](Request q, uint8_t *dst) {
        assert(q.size <= PageBytes && q.offset >= 100 && q.offset + q.size <= 20100);
        for (unsigned i = 0; i < q.size; i += 2) {
            auto sample = ramp((q.offset - 100 + i) / 2);
            memcpy(dst + i, &sample, 2);
        }
        return true;
    }));
    assert(p.cache.startCount == 6);
    p.select(1);
    p.note(60, 64);
    p.tick();
    assert(p.stats.starved == 0);
    for (unsigned i = 1; i < 100; i++) {
        tick();
        for (unsigned j = 0; j < Block; j++)
            assert(p.left[j] == ((ramp(i * Block + j) * 32767 >> 15) * 8192 >> 14));
    }
    assert(!p.stats.starved);
}
static void fx() {
    std::ifstream f("studio/ember.dsp");
    assert(f);
    auto program = dsp::assemble(std::string(std::istreambuf_iterator<char>(f), {}));
    assert(program);
    studio::Fx engine;
    assert(engine.load(std::move(program.program)));
    auto frozen = studio::FxImage::ember();
    for (unsigned cc = 0; cc < 128; cc++) {
        engine.cc(74, cc);
        frozen.cc(74, cc);
        int16_t a[64], b[64];
        for (unsigned j = 0; j < 64; j++)
            a[j] = b[j] = ramp(cc * 7 + j);
        assert(engine.process(a) && frozen.process(b) && !memcmp(a, b, sizeof(a)));
    }
}
int main() {
    invalid();
    events();
    audio();
    unannounced();
    fx();
    puts("Index validation, layer allocation, sustain, program change, wrap, end, starvation and Ember "
         "passed.");
}
