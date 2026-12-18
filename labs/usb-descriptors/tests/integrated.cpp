// Device-independent checks of the real Studio rack, MIDI graph and desk.
#include "live.hpp"
#include "dsp/program.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <random>
#include <vector>

namespace dsp {
using Kernel = Sample (*)(Sample, Word*);
bool studioChain(Kernel, Word*, Kernel, Word*, Kernel, Word*, Sample*, int);
} // namespace dsp
namespace {
std::vector<engine::Midi> notes;
unsigned midi[2];
void testFusion() {
    using namespace dsp;
    std::mt19937 rng(31);
    for (auto id : {5, 7})
        for (int pass = 0; pass < 150; pass++) {
            std::array<Word, 32> a;
            for (auto& r : a)
                r = rng();
            auto b = a;
            Sample out[64];
            auto first = native(id)->group, middle = native(8)->group, last = native(9)->group;
            if (id == 7 && pass & 1)
                middle = nullptr;
            assert(studioChain(first, a.data(), middle, a.data() + 21, last, a.data() + 23, out, 64));
            for (auto x : out) {
                auto y = first(0, b.data());
                if (middle)
                    y = middle(y, b.data() + 21);
                assert(x == last(y, b.data() + 23));
            }
            assert(a == b);
        }
}
} // namespace
namespace duet {
UsbWindow::UsbWindow() : owner(false) {}
UsbWindow::~UsbWindow() = default;
void send(int p, int s, int a, int b) {
    band::input({uint8_t(p), uint8_t(s >> 4), uint8_t(s), uint8_t(a), uint8_t(b)});
}
} // namespace duet
bool studio::scripted() {
    return false;
}
void band::release() {
    notes.clear();
}
void band::output(unsigned dest, engine::Midi m) {
    assert(dest < 5);
    if (dest < 3)
        notes.push_back(m);
    else
        midi[dest - 3]++;
}
int main() {
    using namespace studio;
    testFusion();
    assert(engine::init());
    engine::reset();
    assert(control("master 100"));
    engine::Frame in[64]{}, out[64]{};
    in[3] = {{-24000, 19500}};
    assert(engine::process(in, out, {}));
    assert(out[3].sample[0] == -24000 && out[3].sample[1] == 19500);
    assert(control("strip 0 100 64 1"));
    assert(engine::process(in, out, {}));
    assert(!out[3].sample[0] && out[3].sample[1] == 19500);
    // Pan can attenuate a connected output, but cannot create a missing route.
    in[3].sample[1] = 0;
    assert(control("strip 0 100 127 0"));
    assert(engine::process(in, out, {}));
    assert(!out[3].sample[0] && !out[3].sample[1]);
    assert(control("audio 0 3"));
    assert(engine::process(in, out, {}));
    assert(!out[3].sample[0] && out[3].sample[1] == -24000);
    for (auto bad :
         {"wire 10 64", "wire 2 32", "wire 10 256", "wire 11 1", "audio 5 4", "audio 6 8", "audio 6 4",
          "master 128", "bus 1 4 120", "strip 2 10 112 2", "param 126 80", "bus 0 4 64"})
        assert(!control(bad));
    assert(control("harmony 1"));
    assert(control("key 1 60 102"));
    assert(notes.size() == 3 && midi[0] == 3);
    assert(engine::process(in, out, notes));
    assert((duet::panel() >> 12) == 3);
    assert(control("minor 127") && midi[0] == 5);
    assert(control("key 1 60 0"));
    assert(control("wire 1 17"));
    assert(control("key 2 41 80") && midi[1] == 1);
    assert(control("song 1"));
    assert(control("score flip 1 0 1"));
    auto rows = studio::read("seq", 5);
    uint8_t bytes[6500];
    unsigned n = sizeof bytes;
    assert(save(bytes, n) && n < sizeof bytes);
    assert(control("song 0") && !studio::read("seq", 5));
    assert(restore(bytes, n) && studio::read("seq", 5) == rows);
    assert(!restore(bytes, n - 1));
    for (unsigned set : {0, 1, 2, 3}) {
        band::stop();
        cfg = Setup{};
        cfg.preset = set;
        cfg.bank = set == 1;
        assert(factory(cfg.bank));
        engine::reset();
        configure();
        restorePanel();
        begin(set, true);
        std::array<int, 2> peak{};
        in[3] = {};
        for (int ms = 0; ms < (set == 3 ? 16000 : 4000); ms += 4) {
            if (ms == 8760) {
                // Night Ferry, bar 5. Both right-hand paths use effects.
                assert(peak[0] > 400 && peak[1] > 400);
                assert(cfg.desk.audio[2] == 4 && cfg.desk.audio[3] == 9);
                assert(control("lead") && control("audio 2 0") && control("audio 3 1"));
                assert(control("strip 2 23 127 0") && control("strip 3 85 64 0"));
                assert(control("strip 4 127 64 0"));
            }
            if (ms == 12000)
                peak = {}; // Let both effects decay first.
            if (ms == 14000) {
                assert(peak[0] > 400 && peak[1] == 0);
                // Perform's Stereo mix connects the two synths and kit to both sides.
                assert(control("audio 2 3") && control("audio 3 3") && control("audio 4 3"));
                peak = {};
            }
            band::advance(4);
            for (unsigned k = 0; k < 3; k++) {
                auto count = std::min<size_t>(notes.size(), engine::maxEvents);
                assert(engine::process(in, out, {notes.data(), count}));
                notes.erase(notes.begin(), notes.begin() + count);
                for (auto& f : out)
                    for (int side : {0, 1})
                        peak[side] = std::max(peak[side], std::abs(int(f.sample[side])));
            }
        }
        for (auto p : peak)
            assert(p > 400 && p < 32767);
        assert(!studio::read("seq", 12) && !studio::read("seq", 13));
        if (set == 1) {
            assert(control("lead"));
            assert(control("wire 0 1"));
            for (int key = 60; key < 66; key++)
                duet::send(1, 144, key, 99);
            assert(engine::process(in, out, notes));
            assert((duet::panel() >> 8) == 6);
        }
    }
    band::stop();
    band::replaceChord(nullptr);
    puts("Studio passed · fusion, mixer, MIDI, project, autonomous playback, six voices");
}
