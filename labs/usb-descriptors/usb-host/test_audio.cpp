// Run the real host state machine and synth with a synthetic USB control/ISO transport.
#include "player.hpp"
#include "patchbay.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
using namespace bridge;
constexpr unsigned CFG_TUH_DEVICE_MAX = 2, TUSB_SPEED_FULL = 2, XFER_RESULT_SUCCESS = 0;
Device dev[3];
unsigned tuh_speed_get(Byte) {
    return TUSB_SPEED_FULL;
}
void logf_usb(const char*, ...) {}
uint32_t time_us_32() {
    static uint32_t t;
    return t += 10;
}
struct tusb_control_request_t {
    unsigned bmRequestType, bRequest, wValue, wIndex, wLength;
};
struct tuh_xfer_t {
    Byte daddr{};
    tusb_control_request_t* setup{};
    Byte* buffer{};
    void (*complete_cb)(tuh_xfer_t*){};
    unsigned user_data{}, result{}, actual_len{};
};
tuh_xfer_t pending;
bool tuh_control_xfer(tuh_xfer_t* x) {
    assert(x->setup->wValue == 256);
    if (x->setup->bmRequestType == 0xa1) {
        x->buffer[0] = 0x80;
        x->buffer[1] = 0xbb;
        x->actual_len = 4;
    } else
        assert(x->setup->bmRequestType == 0x22 && x->setup->wLength == 3);
    pending = *x;
    return true;
}
bool tuh_interface_set(Byte addr, Byte, Byte, void (*done)(tuh_xfer_t*), unsigned id) {
    pending = {};
    pending.daddr = addr;
    pending.complete_cb = done;
    pending.user_data = id;
    return true;
}
#include "stream.hpp"
std::vector<Byte> pcm;
bool failOut, failMic;
extern "C" int audio_sof() {
    return 1;
}
extern "C" int audio_iso(Byte, Byte ep, Byte* data, unsigned n, uint32_t) {
    if (ep & 128) {
        if (failMic)
            return -1;
        assert(n == 98);
        for (unsigned i = 0; i < 48; i++) {
            data[i * 2] = 0;
            data[i * 2 + 1] = 16;
        }
        return 96;
    }
    if (failOut)
        return -1;
    assert(n == 192);
    pcm.insert(pcm.end(), data, data + n);
    return n;
}
void advance(bool fail = false) {
    setupAudio();
    assert(session.pending);
    pending.result = fail;
    pending.complete_cb(&pending);
}
void step() {
    while (player::output.size() < 256)
        assert(player::render());
    audioFrame();
}
int main() {
    constexpr Byte headset[] = {
        9,  4,   1,  0,   0,   1, 2, 0,  0,  9,   4,   1,   1, 1, 1,   2,  0,  0,   7,  36, 1, 1,  1,
        1,  0,   11, 36,  2,   1, 6, 4,  24, 1,   128, 187, 0, 9, 5,   1,  9,  255, 3,  1,  0, 0,  9,
        4,  1,   2,  1,   1,   2, 0, 0,  7,  36,  1,   1,   1, 1, 0,   14, 36, 2,   1,  2,  2, 16, 2,
        68, 172, 0,  128, 187, 0, 9, 5,  1,  9,   196, 0,   1, 0, 0,   7,  37, 1,   1,  0,  0, 0,  9,
        4,  2,   0,  0,   1,   2, 0, 0,  9,  4,   2,   1,   1, 1, 2,   0,  0,  7,   36, 1,  2, 1,  1,
        0,  11,  36, 2,   1,   1, 2, 16, 1,  128, 187, 0,   9, 5, 130, 5,  98, 0,   1,  0,  0};
    auto& cat = profiles[1];
    cat.scan(headset);
    assert(cat.count == 3 && cat.rejected == 1);
    auto play = cat.pick();
    assert(play && play->rate == 48000 && play->alt == 2 && play->programmable);
    auto mic = cat.pick(play);
    assert(mic && mic->ep == 130);
    mic->maxBytes = 900;
    assert(!cat.pick(play));
    mic->maxBytes = 98;
    constexpr Byte mono[] = {9, 4, 3, 1, 1,  1, 2,   0,  0, 7, 36, 1,   2, 1,  1, 0, 11, 36,
                             2, 1, 1, 2, 16, 1, 128, 62, 0, 9, 5,  131, 5, 34, 0, 1, 0,  0};
    Catalog phone;
    phone.scan(mono);
    assert(phone.pick(play) && phone.pick(play)->rate == 16000);
    PacketClock c;
    auto slow = *play;
    slow.rate = 44100;
    unsigned frames = 0;
    for (int i = 0; i < 1000; ++i)
        frames += c.frames(slow);
    assert(frames == 44100);
    assert(c.adjust(*play, std::array<Byte, 3>{0, 0, 12}));
    assert(c.frames(*play) == 48);
    assert(!c.adjust(*play, std::array<Byte, 3>{255, 255, 255}));
    Byte sample[24];
    for (unsigned w = 2; w <= 4; ++w) {
        Format f{6, w, 16};
        pack(sample, f, -31001, 30000);
        assert(unpack(sample, f, 0) == -31001 && unpack(sample, f, 1) == 30000 && unpack(sample, f, 5) == 0);
    }
    assert(engine::init());
    engine::reset();
    dev[1].mounted = true;
    advance();
    advance();
    advance();
    assert(session.phase == Session::Running && session.in);
    player::ready = player::generation;
    for (int i = 0; i < 950; ++i)
        step();
    assert(session.audio.packets == 949 && !session.audio.under && !player::input.size());
    assert(std::count_if(pcm.begin(), pcm.end(), [](Byte x) { return x != 0; }) > 10000);
    assert(session.audio.peak == 4096 && session.audio.captures == 949);
    auto file = fopen("build/startup.pcm", "wb");
    assert(file);
    fwrite(pcm.data(), 1, pcm.size(), file);
    fclose(file);
    pcm.clear();
    player::send({9, 145, 48, 90});
    player::send({9, 144, 72, 80});
    for (int i = 0; i < 100; ++i)
        step();
    assert((duet::panel() & 0xff00) == 0x1100);
    engine::reset();
    Patchbay surface;
    Pair apcPair{129, 2, 64, 64, false, true, 1, 2, 2};
    assert(surface.attach(2, {0x09e8, 0x004e, 1}, apcPair) == 0);
    auto inject = [&](Packet p) {
        surface.receive(dev, 2, p, [](Byte part, Packet value) { player::send(value, part); });
        for (int i = 0; i < 12; i++)
            step();
    };
    inject({25, 144, 33, 127}); // add Reed
    inject({25, 144, 33, 0});
    assert(!(duet::panel() & 0xff00));
    inject({9, 144, 60, 90});
    assert((duet::panel() & 0xff00) == 0x1100);
    inject({25, 144, 32, 127}); // remove Prism with the key held
    assert((duet::panel() & 0xff00) == 0x1000);
    inject({25, 144, 39, 127}); // mute
    assert(!(duet::panel() & 0xff00));
    duet::fx(0, 0);
    for (Byte cc = 48; cc <= 55; ++cc)
        inject({27, 176, cc, 1});
    assert((duet::panel() & 255) == 0x11);
    assert((engine::knobsFor(0) & 0xff00ff) == (102u << 16 | 14u));
    assert((engine::knobsFor(1) & 0xff00ff) == (102u << 16 | 98u));
    assert(duet::fxState() == (1u << 16 | 66u << 8 | 1u));
    inject({27, 176, 48, 127});
    assert((duet::panel() & 255) == 0x10);
    puts("APC keybed to both VM parts, live removal and mute passed");
    player::send({11, 176, 91, 100});
    step();
    assert(player::input.size() == 48);
    failMic = true;
    for (int i = 0; i < 24; ++i)
        step();
    assert(session.phase == Session::DropCapture);
    advance();
    assert(!session.in && session.phase == Session::Running);
    failOut = true;
    for (int i = 0; i < 12; ++i)
        step();
    assert(session.phase == Session::DropPlay);
    advance();
    assert(cat.pick()->rate == 44100);
    advance();
    advance(true);
    advance();
    setupAudio();
    assert(!cat.pick() && session.phase == Session::Idle && dev[1].mounted);
    constexpr Byte uac2[] = {9, 4,  0, 0,  0, 1,  1,  32, 0, 8, 36, 10, 7, 3, 7, 0,   0,  9, 4, 1, 1,
                             2, 1,  2, 32, 0, 16, 36, 1,  1, 0, 1,  1,  0, 0, 0, 2,   0,  0, 0, 0, 0,
                             6, 36, 2, 1,  3, 24, 7,  5,  1, 5, 38, 1,  1, 7, 5, 129, 17, 4, 0, 1};
    profiles[2].scan(uac2);
    dev[2].mounted = true;
    advance();
    advance();
    assert(session.phase == Session::Running && session.out->feedback == 129 && session.out->fmt.width == 3);
    puts("UAC1 duplex, synth, runtime fallback, UAC2 current clock and explicit feedback passed");
}
