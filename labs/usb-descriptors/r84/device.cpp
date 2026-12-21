// R84: USB and fixed-point playback stay on core 0. Only the R43 shell and
// R47 song owner run on core 1. No user media, microphones or speaker pins.
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "pico/multicore.h"
#include "hardware/watchdog.h"
#include "hardware/structs/watchdog.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/usb.h"
#include "hardware/structs/usb_dpram.h"
#include "hardware/sync.h"
#include "tusb.h"
#include "audio.hpp"
#include "adapter.hpp"
#include "operator_line.hpp"
#include "port.hpp"
#include "record.hpp"
#include "player.hpp"
#include <atomic>
#include <cstdio>
#include <cstring>

namespace {
constexpr tusb_desc_device_t device{18, 1, 0x0200, 0xef, 2, 1, 64, 0xcafe, 0x4084, 0x0100, 1, 2, 3, 1};
constexpr uint8_t config[] = {
    TUD_CONFIG_DESCRIPTOR(1, 4, 0, TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN + CFG_TUD_AUDIO_FUNC_1_DESC_LEN, 0,
                          100),
    TUD_CDC_DESCRIPTOR(0, 0, 0x81, 8, 2, 0x82, 64),
    TUD_AUDIO_DESC_IAD(2, 2, 4),
    TUD_AUDIO_DESC_STD_AC(2, 0, 4),
    TUD_AUDIO_DESC_CS_AC(0x0200, 10, 37, 0),
    TUD_AUDIO_DESC_CLK_SRC(1, 5, 5, 0, 0),
    TUD_AUDIO_DESC_INPUT_TERM(2, 0x0603, 0, 1, 2, 3, 0, 0, 0),
    TUD_AUDIO_DESC_OUTPUT_TERM(3, 0x0101, 0, 2, 1, 0, 0),
    TUD_AUDIO_DESC_STD_AS_INT(3, 0, 0, 4),
    TUD_AUDIO_DESC_STD_AS_INT(3, 1, 1, 4),
    TUD_AUDIO_DESC_CS_AS_INT(3, 0, 1, 1, 2, 3, 0),
    TUD_AUDIO_DESC_TYPE_I_FORMAT(2, 16),
    TUD_AUDIO_DESC_STD_AS_ISO_EP(0x83, 0x0d, 192, 1),
    TUD_AUDIO_DESC_CS_AS_ISO_EP(0, 0, 0, 0)};
static_assert(sizeof config == TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN + CFG_TUD_AUDIO_FUNC_1_DESC_LEN);
char uid[17];
lab::OperatorLine native;
Player music;

// A queued reply cannot cross the DTR boundary. Only the receiving core
// consumes each queue. Console reset never reaches the PCM player.
struct Block {
    uint32_t generation, n;
    char data[64];
};
mm::Ring<Block, 8> rx;
mm::Ring<Block, 32> tx;
std::atomic<uint32_t> generation{}, ready{}, run{}, beat{}, played{}, opens{}, closes{}, packets{},
    shortPackets{}, lastDown{}, lastUp{}, gap{}, peak{}, skips{}, epochChanges{}, stream{}, drop{};
uint32_t local, previousFrame;
bool online;
uint32_t lastPacket, workerState, hash = 2166136261u;
std::atomic<uint32_t> digest{}, activePackets{}, maxActive{}, elapsed{}, maxInterval{}, badSof{}, slow{},
    spent{};
uint32_t tStart, tPrev, sofPrev;
bool timed;
void detach() {
    if (!online)
        return;
    online = false;
    lastDown = played.load();
    closes = closes.load() + 1;
    generation = generation.load() + 1;
    tud_cdc_read_flush();
    tud_cdc_write_clear();
    tx.discard();
}
void digital(bool usb) {
    auto begin = time_us_32();
    // Track the physical full-speed USB frame number through rollover.
    // Count only render-to-render intervals and the final silent boundary.
    // The host can take several ms to start polling an inactive endpoint.
    unsigned sof = usb ? usb_hw->sof_rd & 2047u : 0;
    int16_t pcm[96]{};
    auto state = run.load();
    if (timed && usb) {
        elapsed = begin - tStart;
        maxInterval = std::max(maxInterval.load(), begin - tPrev);
        if (((sof - sofPrev) & 2047u) != 1)
            badSof = badSof.load() + 1;
    } else if (usb && (state & 1)) {
        tStart = begin;
    }
    timed = usb && (state & 1);
    tPrev = begin;
    sofPrev = sof;
    if (workerState != state) {
        workerState = state;
        music.reset();
        hash = 2166136261u;
        epochChanges = epochChanges.load() + 1;
    }
    if (state & 1) {
        music.render(pcm);
        for (auto s : pcm)
            hash = (hash ^ uint16_t(s)) * 16777619u;
        digest = hash;
        played = played.load() + 48;
    }
    if (usb) {
        if (lastPacket)
            gap = std::max(gap.load(), begin - lastPacket);
        lastPacket = begin;
        packets = packets.load() + 1;
        if (tud_audio_write(pcm, sizeof pcm) != sizeof pcm)
            shortPackets = shortPackets.load() + 1;
    }
    auto cost = time_us_32() - begin;
    peak = std::max(peak.load(), cost);
    if (timed) {
        activePackets = activePackets.load() + 1;
        maxActive = std::max(maxActive.load(), cost);
        if (cost >= 1000)
            slow = slow.load() + 1;
        spent = spent.load() + cost;
    }
}
alignas(32) uint32_t consoleStack[2048];
void worker() {
    tusb_init();
    ready = 1;
    uint32_t next = time_us_32() + 1000;
    for (;;) {
        if (tud_task_event_ready())
            tud_task_ext(0, false);
        uint32_t now = time_us_32();
        if ((watchdog_hw->scratch[0] >> 24) != 0x84)
            for (;;)
                tight_loop_contents();
        watchdog_hw->scratch[1] = now;
        if (now - beat.load() < 500000)
            watchdog_update();
        if (stream.load())
            next = now + 1000;
        else if (int32_t(now - next) >= 0) {
            if (int32_t(now - next) >= 1000)
                skips = skips.load() + 1;
            digital(false);
            next += 1000;
        }
        if (!online)
            continue;
        if (tud_cdc_available() && rx.size() < 8) {
            Block b{generation.load(), 0, {}};
            b.n = tud_cdc_read(b.data, sizeof b.data);
            if (b.n && !rx.push(&b, 1))
                drop = drop.load() + 1;
        }
        if (tud_cdc_write_available() >= 64 && tx.size()) {
            Block b;
            if (tx.pop(&b, 1) && b.generation == generation.load()) {
                if (tud_cdc_write(b.data, b.n) != b.n)
                    drop = drop.load() + 1;
                tud_cdc_write_flush();
            }
        }
    }
}
} // namespace

extern "C" {
// Retain the stacked PC and LR for a fault before the watchdog restarts.
// Use no GPIO or stdio here. Both cores run with MSP.
__attribute__((naked)) void isr_hardfault() {
    asm volatile("mrs r0, msp\n"
                 "ldr r1, =0x4005800c\n"
                 "ldr r2, [r0, #24]\n"
                 "str r2, [r1, #4]\n"
                 "ldr r2, [r0, #20]\n"
                 "str r2, [r1, #8]\n"
                 "ldr r2, =0xfa170000\n"
                 "str r2, [r1]\n"
                 "1: b 1b\n");
}
uint8_t const* tud_descriptor_device_cb() {
    return reinterpret_cast<uint8_t const*>(&device);
}
uint8_t const* tud_descriptor_configuration_cb(uint8_t) {
    return config;
}
uint16_t const* tud_descriptor_string_cb(uint8_t id, uint16_t) {
    static uint16_t desc[32];
    const char* text[] = {"", "miniMIDI", "miniMIDI Studio R84", uid, "Studio digital"};
    if (!id) {
        desc[0] = 0x0304;
        desc[1] = 0x0409;
        return desc;
    }
    if (id >= std::size(text))
        return nullptr;
    auto n = strlen(text[id]);
    desc[0] = 0x0302 + 2 * n;
    for (unsigned i = 0; i < n; ++i)
        desc[i + 1] = text[id][i];
    return desc;
}
void tud_cdc_line_state_cb(uint8_t, bool dtr, bool) {
    if (!dtr)
        detach();
    else if (!online) {
        online = true;
        lastUp = played.load();
        opens = opens.load() + 1;
    }
}
void tud_umount_cb() {
    detach();
    stream = 0;
    lastPacket = 0;
}
bool tud_audio_get_req_entity_cb(uint8_t port, tusb_control_request_t const* req) {
    if ((req->wIndex >> 8) != 1)
        return false;
    uint32_t rate = 48000;
    uint8_t range[] = {1, 0, 128, 187, 0, 0, 128, 187, 0, 0, 0, 0, 0, 0}, valid = 1;
    if (req->wValue == 0x100 && req->bRequest == 1)
        return tud_audio_buffer_and_schedule_control_xfer(port, req, &rate, 4);
    if (req->wValue == 0x100 && req->bRequest == 2)
        return tud_audio_buffer_and_schedule_control_xfer(port, req, range, 14);
    return req->wValue == 0x200 && req->bRequest == 1 &&
           tud_audio_buffer_and_schedule_control_xfer(port, req, &valid, 1);
}
bool tud_audio_set_itf_cb(uint8_t, tusb_control_request_t const* req) {
    stream = req->wValue == 1;
    if (!req->wValue)
        lastPacket = 0;
    return true;
}
bool tud_audio_set_itf_close_EP_cb(uint8_t, tusb_control_request_t const* req) {
    if (req->wIndex != 3)
        return false;
    // Same workaround as firmware/device.cpp for TinyUSB 86ad6e56.
    // The host can probe the capture alt several times before opening CDC.
    // ISO_ALLOC skips endpoint close. Retire only outstanding EP83 IN.
    auto mask = save_and_disable_interrupts();
    usb_dpram->ep_ctrl[2].in = 0;
    usb_dpram->ep_buf_ctrl[3].in = 0;
    restore_interrupts(mask);
    stream = 0;
    lastPacket = 0;
    return true;
}
bool tud_audio_tx_done_pre_load_cb(uint8_t, uint8_t, uint8_t, uint8_t) {
    stream = 1;
    digital(true);
    return true;
}
}

namespace port {
unsigned space() {
    return tx.size() < 32 ? 64 : 0;
}
size_t write(const char* data, size_t n) {
    if (!n || n > 64)
        return 0;
    Block b{local, unsigned(n), {}};
    memcpy(b.data, data, n);
    return tx.push(&b, 1) ? n : 0;
}
void advance() {
    bool active = recording::song.transport().playing;
    auto frames = played.load();
    unsigned state = run.load();
    if (bool(state & 1) != active)
        run = state + 1;
    else if (active && frames != previousFrame)
        recording::song.advance(frames - previousFrame);
    previousFrame = frames;
}
void scope() {
    char s[512];
    int n =
        snprintf(s, sizeof s,
                 "played=%u packets=%u input=%u short=%u gap=%u peak=%u skip=%u transport=%u hash=%08x "
                 "opens=%u closes=%u down=%u up=%u drops=%u active=%u worst=%u elapsed=%u interval=%u "
                 "sofErrors=%u late=%u spent=%u\n",
                 played.load(), packets.load(), stream.load(), shortPackets.load(), gap.load(), peak.load(),
                 skips.load(), epochChanges.load(), digest.load(), opens.load(), closes.load(),
                 lastDown.load(), lastUp.load(), drop.load(), activePackets.load(), maxActive.load(),
                 elapsed.load(), maxInterval.load(), badSof.load(), slow.load(), spent.load());
    if (n <= 0 || n >= int(sizeof s))
        return;
    for (int pos = 0; pos < n; pos += 64)
        write(s + pos, std::min(64, n - pos));
}
} // namespace port

void control() {
    lab::init();
    while (!ready.load())
        tight_loop_contents();
    while (true) {
        for (int p = 2; p <= 22; ++p)
            if (io_bank0_hw->io[p].status & 0x2000)
                watchdog_reboot(0, 0, 1);
        beat = time_us_32();
        if ((watchdog_hw->scratch[0] >> 24) == 0x84)
            watchdog_hw->scratch[2] = beat.load();
        uint32_t gen = generation.load();
        if (local != gen) {
            native.reset();
            lab::disconnect();
            local = gen;
        }
        Block b;
        if (rx.pop(&b, 1) && b.generation == local) {
            for (unsigned i = 0; i < b.n; ++i) {
                char c = b.data[i];
                if (!native.consume(c, c == '!' && lab::lineStart(), [](const char* q) {
                        if (!strcmp(q, "scope"))
                            port::scope();
                        else if (!lab::special(q))
                            port::write("ERR\n", 4);
                    }))
                    lab::input(c);
            }
        }
        lab::poll(true);
        busy_wait_us_32(80);
    }
}

int main() {
    watchdog_enable(4000, false);
    pico_get_unique_board_id_string(uid, sizeof uid);
    if (strcmp(uid, "5044187888936B1C"))
        for (;;)
            tight_loop_contents();
    watchdog_hw->scratch[0] = 0x84000000 | watchdog_caused_reboot();
    multicore_launch_core1_with_stack(control, consoleStack, sizeof consoleStack);
    worker();
}
