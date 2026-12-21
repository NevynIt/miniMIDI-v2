#include "music.hpp"
#include "embedded.hpp"
#include <cassert>
#include <cstdio>
#include <new>
using namespace live;
using namespace r99;

static uint8_t arena[mmb1::sd_limit];
static mmb1::Bank sd, rom;
static Music m;
static int16_t block[128];
static constexpr Owner keys{0, 7}, seq{6, 1};
static int tick(Player &p, int t = 2) {
    int dry[8]{};
    p.mix(dry);
    for (int i = 0; i < 8; ++i)
        if (i != t)
            assert(!dry[i]);
    return dry[t];
}
static void vectors(const mmb1::Bank &bank, const char *name) {
    Player p;
    p.bind(&bank);
    for (int i = 0; i < 10; ++i) {
        auto *s = bank.find(i);
        if (!s)
            continue;
        for (auto v : {32, 64, 96, 127}) {
            static int16_t samples[65536], even[32768];
            assert(p.strike(keys, 2, i, s->root, v));
            for (unsigned j = 0; j < s->frames; ++j) {
                const int a = s->at(j), b = s->at(j + 1);
                samples[2 * j] = even[j] = tick(p);
                samples[2 * j + 1] = tick(p);
                assert(even[j] == a * v / 127);
                assert(samples[2 * j + 1] == (a + b) / 2 * v / 127);
            }
            assert(!p.active() && !tick(p));
            printf("%s,%d,%d,%u,%08x,%08x\n", name, i, v, 2 * s->frames,
                   mmb1::crc32(reinterpret_cast<uint8_t *>(even), 2 * s->frames),
                   mmb1::crc32(reinterpret_cast<uint8_t *>(samples), 4 * s->frames));
        }
    }
}
static void player() {
    Player p;
    p.bind(&sd, &rom);
    for (int kit = 0; kit < 8; ++kit)
        for (int n = 0; n < 128; ++n) {
            unsigned sound = drumSound(kit, n);
            assert(p.strike(keys, 0, sound % 8, n, 127, sound / 8));
            auto &v = p.voice(0);
            assert(v.sample == sd.find(sound % 8) && v.step == 256u * mmb1::tuning_q7[sound / 8]);
            tick(p, 0);
            assert(v.pos == v.step);
            p.panic();
        }
    assert(!p.strike(keys, 8, 2, 60, 127) && !p.strike(keys, 0, 10, 60, 1));
    assert(!p.strike(keys, 0, 1, 128, 127) && !p.strike(keys, 0, 1, 60, 128));
    assert(!p.strike(keys, 0, 1, 60, 0) && !p.strike(keys, 0, 0, 60, 1, 8));
    for (int key : {0, 48, 60, 72, 127}) {
        assert(p.strike(keys, 2, 8, key, 127, 0, 0));
        auto step = p.voice(0).step;
        if (key >= 48 && key <= 72)
            assert(step == (16384u << ((key - 48) / 12)));
        unsigned duration = 0;
        while (p.active()) {
            tick(p);
            ++duration;
        }
        assert(duration == ((sd.find(8)->frames << 16) + step - 1) / step);
    }
    auto partial = sd;
    partial.sounds[1] = {};
    p.bind(&partial, &rom);
    assert(p.strike(keys, 2, 8, 62, 90, 0, 0));
    assert(p.strike(seq, 2, 8, 62, 85, 0, 1));
    assert(p.strike(keys, 0, 1, 36, 64));
    assert(p.voice(2).sample == rom.find(1));
    assert(p.strike(keys, 0, 2, 38, 127));
    assert(p.strike(keys, 0, 0, 36, 127));
    assert(p.active() == 4 && p.steals == 1 && p.voice(2).id == 0);
    p.release(1);
    assert(p.strike(keys, 5, 9, 72, 127, 0, 2));
    assert(p.voice(1).id == 9 && p.steals == 2);
    p.bind(nullptr, &rom);
    assert(!p.strike(keys, 5, 9, 72, 80) && p.voice(1).sample == partial.find(9));
    assert(p.strike({0, 8}, 2, 8, 62, 70, 0, 0));
    p.detach(keys);
    assert(p.active() == 1 && p.voice(0).sample == rom.find(8));
    p.release(0);
    for (int i = 0; i < 64; i++)
        tick(p);
    assert(!p.active());
    p.bind(nullptr);
    assert(!p.strike(seq, 0, 2, 38, 100));
}
static void start() {
    new (&m) Music();
    m.init();
    m.attacks.bind(&sd, &rom);
    m.attackSession[0] = 7;
}
static void midi(int src, int at, int status, int a, int b = 0) {
    assert(m.enqueue(src, {byte(at), byte(status), byte(a), byte(b)}));
}
static bool held(int src, int key) {
    for (auto &v : m.voice)
        if (v.held && v.src == src && v.key == key)
            return true;
    return false;
}
static void ownership() {
    start();
    midi(0, 28, 144, 62, 127);
    midi(0, 30, 176, 64, 127);
    midi(0, 31, 128, 62);
    midi(6, 47, 144, 62, 111);
    m.render(block, 48);
    assert(!m.drops && held(0, 62) && held(6, 62) && m.attacks.active() == 2);
    for (int j = 0; j < 56; ++j)
        assert(!block[j]);
    assert(m.attacks.voice(0).pos == 20 * m.attacks.voice(0).step);
    assert(m.attacks.voice(1).pos == m.attacks.voice(1).step);
    assert(!m.attacks.voice(0).fade);
    m.detachLayer(0, 6);
    assert(m.attacks.active() == 2);
    m.detachLayer(0, 7);
    assert(!m.pedal[0] && !held(0, 62) && held(6, 62) && m.attacks.active() == 1);
    midi(0, 0, 144, 62, 80);
    midi(6, 1, 128, 62);
    m.render(block, 48);
    m.detachLayer(0, 7);
    m.render(block, 48);
    assert(m.attacks.active() == 1 && held(0, 62) && !held(6, 62));
    midi(0, 0, 176, 64, 127);
    midi(0, 1, 128, 62);
    m.render(block, 48);
    assert(held(0, 62));
    midi(0, 47, 176, 64, 0);
    m.render(block, 48);
    assert(!held(0, 62) && m.attacks.active() == 1);
    m.render(block, 64);
    assert(!m.attacks.active());
    start();
    for (int i = 0; i < 17; i++)
        midi(0, i, 144, 40 + i, 60 + i);
    m.render(block, 48);
    assert(m.attacks.active() == 4 && m.attacks.steals > 0 && !m.drops);
    for (unsigned i = 0; i < 4; i++) {
        const auto &v = m.attacks.voice(i);
        assert(v.slot < 16 && m.voice[v.slot].goal == 100 * v.velocity);
    }
    m.quiet();
    m.panic = true;
    m.render(block, 64);
    assert(!m.attacks.active());
    for (auto x : block)
        assert(!x);
    start();
    m.attacks.bind(nullptr, &rom);
    midi(Music::direct + 5, 0, 144, 72, 127);
    midi(Music::direct, 7, 144, 36, 127);
    m.render(block, 48);
    assert(held(Music::direct + 5, 72) && m.attacks.active() == 1 && !m.soundingDrums);
    m.quiet();
    m.attacks.bind(nullptr);
    midi(Music::direct, 0, 144, 36, 127);
    m.render(block, 48);
    assert(m.soundingDrums && !m.attacks.active());
}
int main() {
    auto *f = fopen("build-r99/bank/stage/BANK.BIN", "rb");
    assert(f);
    size_t n = fread(arena, 1, sizeof arena, f);
    fclose(f);
    assert(n == 64648 && mmb1::crc32(arena, n) == 0xbf5ab681);
    assert(mmb1::decode(arena, n, sd) == mmb1::Error::ok);
    assert(mmb1::decode(mmb1::embedded, sizeof mmb1::embedded, rom) == mmb1::Error::ok);
    puts("bank,id,velocity,frames48,sourceCRC,outputCRC");
    vectors(sd, "sd");
    vectors(rom, "flash");
    player();
    ownership();
}
