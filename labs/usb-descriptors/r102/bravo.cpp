// Bravo is a commanded test source. Only UART P1 starts a bounded take.
// USB has exactly one MIDIStreaming interface and two embedded jack pairs.
#include "board.hpp"
#include "device/dcd.h"
#include "marks.hpp"
extern "C" void __real_dcd_event_handler(const dcd_event_t *, bool);
extern "C" void __wrap_dcd_event_handler(const dcd_event_t *ev, bool isr) {
    if (ev->event_id == DCD_EVENT_XFER_COMPLETE && ev->xfer_complete.ep_addr == 0x81 &&
        ev->xfer_complete.result == XFER_RESULT_SUCCESS)
        marks.add(ev->xfer_complete.len, time_us_32());
    __real_dcd_event_handler(ev, isr);
}
static bool connected() {
    return tud_midi_mounted() && tud_ready();
}
using namespace duet;
extern "C" uint8_t const *tud_descriptor_device_cb() {
    static const uint8_t d[] = {18, 1, 0, 2, 0, 0, 0, 64, 0x0d, 0xf0, 0x96, 0, 2, 1, 1, 2, 3, 1};
    return d;
}
extern "C" uint8_t const *tud_descriptor_configuration_cb(uint8_t) {
    constexpr unsigned size = TUD_CONFIG_DESC_LEN + TUD_MIDI_DESC_HEAD_LEN + 2 * TUD_MIDI_DESC_JACK_LEN +
                              2 * TUD_MIDI_DESC_EP_LEN(2);
    static const uint8_t cfg[] = {TUD_CONFIG_DESCRIPTOR(1, 2, 0, size, 0, 100),
                                  TUD_MIDI_DESC_HEAD(0, 0, 2),
                                  TUD_MIDI_DESC_JACK(1),
                                  TUD_MIDI_DESC_JACK(2),
                                  TUD_MIDI_DESC_EP(1, 64, 2),
                                  TUD_MIDI_JACKID_IN_EMB(1),
                                  TUD_MIDI_JACKID_IN_EMB(2),
                                  TUD_MIDI_DESC_EP(0x81, 64, 2),
                                  TUD_MIDI_JACKID_OUT_EMB(1),
                                  TUD_MIDI_JACKID_OUT_EMB(2)};
    static_assert(sizeof cfg == size);
    return cfg;
}
extern "C" uint16_t const *tud_descriptor_string_cb(uint8_t i, uint16_t) {
    const char *s[] = {"", "miniMIDI Labs", "Bravo R102 Replay", uid};
    static uint16_t out[32];
    if (i > 3)
        return nullptr;
    unsigned n = i ? strlen(s[i]) : 1;
    if (!i)
        out[1] = 0x409;
    else
        for (unsigned k = 0; k < n; ++k)
            out[k + 1] = s[i][k];
    out[0] = (3 << 8) | (n * 2 + 2);
    return out;
}
// Same read-only identity layout as R95net for P1 SWD commissioning.
extern "C" {
volatile struct {
    uint32_t magic, ms, commands, reserved;
    char id[17];
} link_status;
}
struct Record {
    Packet packet;
    unsigned sent, late, round;
};
static Record logbook[limit];
struct Take {
    unsigned sent{}, ack{}, wrong{}, wait{}, repaint{}, partial{}, phase{}, lamps{}, badLamp{}, high{};
    unsigned start{}, total{}, speed{}, txHash = fnv, rxHash = fnv;
    bool running{};
    bool packet(Packet p, unsigned due) {
        if (sent >= limit || !connected())
            return false;
        const unsigned t = time_us_32();
        if (!tud_midi_packet_write(p.data())) {
            ++wait;
            return false;
        }
        logbook[sent++] = {p, t, due ? t - due : 0, 0};
        txHash = hash(txHash, p);
        return true;
    }
    void read() {
        Packet p;
        while (tud_midi_packet_read(p.data())) {
            unsigned t = time_us_32();
            if (p[0] == 0x19 && p[1] == 0x96) {
                if (ack >= sent || p != response(ack, logbook[ack].packet)) {
                    ++wrong;
                    continue;
                }
                auto &e = logbook[ack++];
                e.round = t - e.sent;
                if (e.round > high)
                    high = e.round;
            } else {
                ++lamps;
                rxHash = hash(rxHash, p);
                if (!partial)
                    phase = (p == light(0, 1));
                if (p != light(partial, phase)) {
                    ++badLamp;
                    partial = 0;
                    continue;
                }
                if (++partial == 55) {
                    partial = 0;
                    ++repaint;
                }
            }
        }
    }
    void tick() {
        if (!running)
            return;
        if (!connected()) {
            running = false;
            return;
        }
        unsigned next = start + ((sent / beats) * period + bar[sent % beats].us) / speed;
        if (int32_t(time_us_32() - next) < 0)
            return;
        if (packet(bar[sent % beats].p, next) && sent == total)
            running = false;
    }
};
static Take take;
static bool detached = false;
static unsigned mounts, drops, joined, first, full;
extern "C" void tud_mount_cb() {
    ++mounts;
    take.running = false;
    first = full = 0;
    joined = time_us_32();
}
extern "C" void tud_umount_cb() {
    ++drops;
    take.running = false;
}
extern "C" void tud_suspend_cb(bool) {
    take.running = false;
}
static void command(const char *s) {
    ++link_status.commands;
    unsigned n, v;
    if (!strcmp(s, "id"))
        say("LINK 1.0 chip=RP2040 uid=%s via=uart tx=0 rx=1 ms=%u build=R102B rev=2 run=%u audio_oe=%u", uid,
            unsigned(link_status.ms), take.running, outputs(18));
    else if (!strncmp(s, "ping ", 5))
        say("pong %s %s uart", s + 5, uid);
    else if (!strcmp(s, "stat"))
        say("B up=%u cut=%u mounts=%u unmount=%u running=%u tx=%u txhash=%08x wait=%u ack=%u wrong=%u max=%u "
            "lamps=%u pictures=%u partial=%u bad=%u hash=%08x first=%u full=%u audio_oe=%u completed=%u "
            "badmark=%u",
            connected() && !detached, detached, mounts, drops, take.running, take.sent, take.txHash,
            take.wait, take.ack, take.wrong, take.high, take.lamps, take.repaint, take.partial, take.badLamp,
            take.rxHash, first, full, outputs(18), unsigned(marks.length), unsigned(marks.bad));
    else if (!strcmp(s, "stop")) {
        take.running = false;
        say("OK stopped");
    } else if (!strcmp(s, "cut") && !detached) {
        take.running = false;
        detached = true;
        tud_disconnect();
        say("OK detached");
    } else if (!strcmp(s, "join") && detached) {
        take = {};
        marks.clear();
        detached = false;
        tud_connect();
        say("OK joined");
    } else if (take.running)
        say("ERR busy");
    else if (!strcmp(s, "clear")) {
        take = {};
        marks.clear();
        say("OK cleared");
    } else if (numbers(s, "times", n) && n < take.sent) {
        char buf[452];
        int k = 0;
        for (unsigned j = n; j < n + 8 && j < take.sent; ++j) {
            const auto &e = logbook[j];
            k += snprintf(buf + k, sizeof(buf) - k, " %u,%u,%u,%u", e.sent, e.late, e.round,
                          j < marks.length ? marks.when[j] - e.sent : 0);
        }
        say("T%s", buf);
    } else if (detached || !connected())
        say("ERR disconnected");
    else if (numbers(s, "run", n, &v) && n && n <= 16 && v && v <= 32 && !take.sent) {
        take.total = n * beats;
        take.speed = v;
        take.start = time_us_32() + 50000;
        take.running = true;
        say("OK armed");
    } else if (!strcmp(s, "hold")) {
        for (auto p : hold)
            if (!take.packet(p, 0))
                return say("ERR backpressure");
        say("OK chord");
    } else if (!strcmp(s, "tail"))
        say(take.packet(ghost, 0) ? "OK tail" : "ERR tail");
    else if (!strcmp(s, "spill")) {
        for (int i = 0; i < 33; ++i)
            if (!take.packet(i == 32 ? Packet{8, 128, 65, 0} : ghost, 0))
                return say("ERR spill");
        say("OK spill");
    } else if (!strcmp(s, "invalid"))
        say(take.packet(badCable, 0) ? "OK invalid" : "ERR invalid");
    else
        say("ERR");
}
int main() {
    static_assert(PICO_RP2040 && !PICO_NO_FLASH);
    setup(0, bravoID);
    memcpy((void *)link_status.id, uid, 17);
    link_status.magic = 0x4c494e4b;
    tusb_rhport_init_t dev{TUSB_ROLE_DEVICE, TUSB_SPEED_FULL};
    if (!tusb_init(0, &dev))
        reboot();
    for (;;) {
        link_status.ms = to_ms_since_boot(get_absolute_time());
        tud_task_ext(0, false);
        if (!detached && connected()) {
            take.read();
            if (!first && take.lamps)
                first = time_us_32() - joined;
            if (!full && take.repaint)
                full = time_us_32() - joined;
            take.tick();
        }
        console();
        watchdog_update();
    }
}
