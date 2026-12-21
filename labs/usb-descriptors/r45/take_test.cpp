// Drive the same capture loop used by C, including the keyboard gate,
// with a scripted clock, a fake USB port and a nonzero right channel.
#include <cassert>
#include <cstdio>
#include <cstring>
#include "../r19/score.hpp"
#include "meter.hpp"
using namespace r45;
constexpr int uart0 = 0, apc = 4, studio = 2;
bool verified = true;
unsigned clockUs, sofIndex, nextNote, midiTx, red, cleared;
char lastLine[192];
struct Pin {
    unsigned status;
};
struct Pins {
    Pin io[30];
} pins;
Pins* io_bank0_hw = &pins;
bool uart_is_readable_within_us(int, int) {
    return true;
}
int uart_getc(int) {
    static const char* duration = "009";
    return *duration++;
}
bool uart_is_readable(int) {
    return false;
}
void watchdog_update() {}
void pump() {}
void tight_loop_contents() {
    ++clockUs;
}
bool peers() {
    return true;
}
void line(const char* text) {
    strcpy(lastLine, text);
}
uint32_t time_us_32() {
    return clockUs;
}
int audio_sof() {
    clockUs = 1000 * sofIndex;
    return sofIndex++ % 2048;
}
bool alternate(uint8_t) {
    return true;
}
enum Command { Status, Quiet, Dry, Restore };
bool console(Command) {
    return true;
}
int key_poll(uint8_t addr, uint8_t* dst, uint32_t* arrival) {
    assert(addr == apc);
    clockUs += 10;
    *arrival = clockUs;
    if (nextNote == 16 || clockUs / 1000 != 250 + (nextNote / 2) * 1000 + 120 * (nextNote % 2))
        return 0;
    auto msg = phrase::event(nextNote++ % 8);
    memcpy(dst, &msg, 4);
    return 4;
}
int studio_in(uint8_t addr, uint8_t* data, uint32_t deadline) {
    assert(addr == studio);
    clockUs += 155;
    assert(clockUs < deadline);
    if (clockUs / 1000 % 1000 == 255)
        data[2] = 1;
    return 192;
}
bool bulk(uint8_t ep, void* data, unsigned size) {
    if (ep == 5) {
        assert(size == 4);
        ++midiTx;
    } else {
        assert(ep == 1 && size == 16);
        auto p = static_cast<Packet*>(data);
        for (unsigned i = 0; i < 4; i++) {
            assert(p[i].cin == 0x19 && p[i].status == 0x96);
            if (p[i].value)
                ++red;
            else
                ++cleared;
        }
    }
    clockUs += 32;
    return true;
}
#include "take.inc"
int main() {
    take('L');
    assert(why == 0 && !dry && !stream && !lit && !rxErrors);
    assert(nextNote == 16 && livePackets == 16 && !discarded && midiTx == 16);
    assert(meter.pairs == 8 && meter.held == 0 && red && cleared);
    assert(meter.phase[0].ledTx == 0 && meter.phase[1].ledTx > 1000);
    for (unsigned i = 0; i < 16; i += 2) {
        const auto& e = meter.ev[i];
        assert(!e.flags && e.phase == i / 8 && e.onset - e.rx == 5365);
    }
    sofIndex = clockUs = nextNote = midiTx = 0;
    take('A');
    assert(why == 0 && meter.pairs == 8 && !meter.phase[0].ledTx);
    assert(livePackets == 16 && discarded == 16 && midiTx == 16);
    std::puts("Passed live forwarding, automatic busy switch, cleanup and replay isolation");
}
