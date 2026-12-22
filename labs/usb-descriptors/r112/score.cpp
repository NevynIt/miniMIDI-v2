// The pinned R105 player, R99 flash bank and R104 I2C client. Digital only.
#include "pico/multicore.h"
#include "answer.hpp"
#include "r104/bus.hpp"
#include "iso.h"
#include "score.h"
#include <new>
namespace score {
struct Concert {
    r101::Digital port;
    r97::Speaker<r101::Digital> sink{port};
    r101::Player<r101::Digital> player{sink};
    r105::Answer delta;
};
static Concert band;
static halo::Bus bus;
static std::atomic<unsigned> state;
enum { Idle, Begin, Active, Stop };
Result result;
static unsigned table[256];
static void render() {
    for (;;) {
        while (state.load() != Begin)
            tight_loop_contents();
        band.~Concert();
        new (&band) Concert{};
        auto& d = band.delta;
        auto& x = band.player;
        auto& m = x.p.m;
        result = {};
        x.init();
        d.enabled = true;
        unsigned crc = ~0u, bar = ~0u;
        unsigned expected = Begin;
        if (!x.bank || !x.start(0) || !state.compare_exchange_strong(expected, Active)) {
            state.store(Idle);
            continue;
        }
        for (unsigned n = 0; n < blocks && state.load() == Active;) {
            if (n - __atomic_load_n(&iso.consumed, __ATOMIC_ACQUIRE) >= ringSize) {
                tight_loop_contents();
                continue;
            }
            unsigned now = time_us_32();
            int16_t s[96];
            x.service();
            x.score();
            d.before(m);
            m.render(s, 48);
            d.meters(m);
            for (auto v : s) {
                for (unsigned j = 0; j < 16; j += 8) {
                    unsigned b = uint8_t(uint16_t(v) >> j);
                    crc = (crc >> 8) ^ table[(crc ^ b) & 255];
                    bar = (bar >> 8) ^ table[(bar ^ b) & 255];
                }
            }
            for (auto& v : s) {
                v /= 128;
                unsigned a = abs(int(v));
                if (a > result.peak)
                    result.peak = a;
                result.energy += a;
            }
            publish(n, s);
            ++n;
            if (!(n % 2000)) {
                result.bar[n / 2000 - 1] = ~bar;
                bar = ~0u;
            }
            result.n = n;
            unsigned cost = time_us_32() - now;
            result.compute += cost;
            if (cost > result.worst)
                result.worst = cost;
            if (cost >= 1000)
                result.over++;
        }
        result.crc = ~crc;
        result.asked = d.asked;
        result.got = d.accepted;
        result.fault = d.faults;
        result.keys = d.keys;
        result.turn = d.turnFrames;
        result.drops = m.drops;
        band.sink.panic();
        x.service();
        d.before(m);
        d.meters(m);
        result.ons = d.ons;
        result.offs = d.offs;
        result.gates = d.held;
        result.voices = d.sounding;
        state.store(Idle);
    }
}
void init() {
    for (unsigned n = 0; n < 256; n++) {
        unsigned c = n;
        for (int i = 0; i < 8; i++)
            c = (c >> 1) ^ ((c & 1) ? 0xedb88320u : 0);
        table[n] = c;
    }
    bus.begin();
    multicore_launch_core1(render);
}
bool idle() {
    return state.load() == Idle && !bus.busy();
}
bool play() {
    if (!idle())
        return false;
    state.store(Begin);
    return true;
}
void service() {
    if (state.load() == Active)
        band.delta.wire.poll(bus);
    else if (bus.busy())
        bus.poll();
}
void panic() {
    unsigned s = Active;
    if (!state.compare_exchange_strong(s, Stop) && s == Begin) {
        // A Begin cannot wait for any device. Let core 1 acknowledge it.
        while (state.load() == Begin)
            tight_loop_contents();
        s = Active;
        state.compare_exchange_strong(s, Stop);
    }
}
} // namespace score
