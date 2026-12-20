// R50. The R33 ROM recovery contract from DSP-VM and the lab's own composite
// device. Only the USB controller and the designated USB + sense pins are used.
#include "boot/picoboot_constants.h"
#include "hardware/clocks.h"
#include "hardware/sync.h"
#include "hardware/structs/watchdog.h"
#include "hardware/watchdog.h"
#include "hardware/pio.h"
#include "pico/bootrom.h"
#include "pico/runtime.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "roles.hpp"
#include <cstdio>
#include <cstring>
#define MM_INCLUDE_DESCRIPTORS
#include "profile.h"
#include "tusb.h"
#include "host/hcd.h"
#include "pio_usb.h"

static_assert(PICO_RP2350 && !PICO_RP2350A);
static_assert(MM_CHANNELS == 2 && MM_MIDI_PORTS == 4);
extern unsigned disk_reads;
void pico_drive_mount();
namespace {
constexpr unsigned guardMs = 10000;
static_assert(guardMs * 1000 <= WATCHDOG_LOAD_BITS);
void recovery() {
    // The ROM programs the watchdog's BOOTSEL destination. watchdog_enable()
    // would overwrite its scratch state. Only the foreground may reload it.
    if (rom_reboot(REBOOT2_FLAG_REBOOT_TYPE_BOOTSEL, guardMs, 0, 0) != 0 ||
        !(watchdog_hw->ctrl & WATCHDOG_CTRL_ENABLE_BITS))
        rom_reset_usb_boot(0, 0);
}
PICO_RUNTIME_INIT_FUNC(recovery, "00080");

using roles::Mode;
Mode mode;
char uid[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
unsigned high, boot, loops, echoRx, echoTx, drops, apcRx, apcTx, apcDone;
unsigned lastFrame, lastChange;
uint64_t lease;
bool echoEnabled;
uint8_t panel = 0xff;
uint32_t clockReads;
// Time completed data packets, excluding any zero-length priming transfers.
// Read the counters with IRQs masked only for the copy, never while formatting.
struct Stream {
    unsigned bytes, packets, first, last, maxGap, otherSize, fifoErrors;
    void record(unsigned n, bool fifoOK) {
        if (!fifoOK)
            ++fifoErrors;
        if (!n)
            return;
        unsigned now = time_us_32();
        if (!packets)
            first = now;
        else if (now - last > maxGap)
            maxGap = now - last;
        last = now;
        ++packets;
        bytes += n;
        otherSize += n != 192;
    }
};
Stream capture, playback;
Stream snapshot(const Stream& counters) {
    auto irq = save_and_disable_interrupts();
    auto result = counters;
    restore_interrupts(irq);
    return result;
}
unsigned activeHost() {
    return mode == Mode::NativeHost ? 0 : 1;
}
bool device() {
    return mode == Mode::DeviceWithPio;
}
void reply(const char* msg) {
    tud_cdc_write_str(msg);
    tud_cdc_write_flush();
}
void acknowledge(const char* msg) {
    reply(msg);
    const auto t = time_us_32();
    while (time_us_32() - t < 50000)
        tud_task_ext(0, false);
}
unsigned hostFrame() {
    return device() ? pio_usb_host_get_frame_number() : hcd_frame_number(0);
}
void inventory() {
    unsigned hubs = 0, devices = 0;
    for (unsigned i = 1; i <= CFG_TUH_DEVICE_MAX + CFG_TUH_HUB; ++i) {
        if (!tuh_mounted(i))
            continue;
        if (i > CFG_TUH_DEVICE_MAX)
            ++hubs;
        else
            ++devices;
    }
    char info[176];
    snprintf(info, sizeof info, "R50 PORTS hubs=%u devices=%u apc=%u frames=%u sm=%u rx=%u tx=%u done=%u\n",
             hubs, devices, unsigned(panel != 0xff), hostFrame(), unsigned(pio0->ctrl & 15), apcRx, apcTx,
             apcDone);
    reply(info);
}
void command(const char* s) {
    if (!strcmp(s, "BOOTSEL")) {
        acknowledge("R50 BOOTSEL\n");
        rom_reset_usb_boot(0, 0);
    }
    if (!strcmp(s, "INFO")) {
        char info[192];
        snprintf(info, sizeof info,
                 "R50 uid=%s image=roles hz=%u boot=%u high=%u native=device pio=host guard_us=%u keep=%u\n",
                 uid, unsigned(clock_get_hz(clk_sys)), boot, high,
                 unsigned(watchdog_hw->ctrl & WATCHDOG_CTRL_TIME_BITS), unsigned(time_us_64() < lease));
        return reply(info);
    }
    if (!strcmp(s, "KEEP")) {
        lease = time_us_64() + 30000000;
        return reply("R50 KEEP\n");
    }
    if (!strcmp(s, "PORTS"))
        return inventory();
    if (!strcmp(s, "IN") || !strcmp(s, "OUT")) {
        auto count = snapshot(*s == 'I' ? capture : playback);
        char stats[160];
        snprintf(stats, sizeof stats,
                 "R50 %s bytes=%u packets=%u span_us=%u max_gap_us=%u other=%u fifo=%u\n", s, count.bytes,
                 count.packets, count.last - count.first, count.maxGap, count.otherSize, count.fifoErrors);
        return reply(stats);
    }
    if (!strcmp(s, "STATS")) {
        char stats[200];
        snprintf(stats, sizeof stats,
                 "R50 STATS loops=%u rx=%u tx=%u drops=%u sectors=%u clock=%u in=%u out=%u echo=%u\n", loops,
                 echoRx, echoTx, drops, disk_reads, clockReads, snapshot(capture).bytes,
                 snapshot(playback).bytes, unsigned(echoEnabled));
        return reply(stats);
    }
    if (time_us_64() < lease) {
        if (!strcmp(s, "ECHO 1") || !strcmp(s, "ECHO 0")) {
            echoEnabled = s[5] == '1';
            return reply(echoEnabled ? "R50 ECHO 1\n" : "R50 ECHO 0\n");
        }
        // A guarded fault injection. Stop all foreground and USB progress.
        if (!strcmp(s, "TEST STALL")) {
            acknowledge("R50 STALL\n");
            (void)save_and_disable_interrupts();
            for (;;)
                tight_loop_contents();
        }
    }
    reply("R50 ERR\n");
}
char line[64];
unsigned used;
void serial() {
    for (unsigned j = 0; j < 64 && tud_cdc_available(); ++j) {
        int c = tud_cdc_read_char();
        if (c == '\r' || c == '\n') {
            unsigned n = used;
            used = 0;
            if (n && n < sizeof line) {
                line[n] = 0;
                command(line);
                return;
            }
        } else if (c < 32 || c > 126)
            used = sizeof line;
        else if (used < sizeof line)
            line[used++] = char(c);
    }
}
void midi() {
    uint8_t pkt[4];
    for (unsigned n = 0; n < 16 && tud_midi_packet_read(pkt); ++n) {
        ++echoRx;
        if (!echoEnabled || time_us_64() >= lease)
            continue;
        if (tud_midi_packet_write(pkt))
            ++echoTx;
        else
            ++drops;
    }
}
// Only the panel cable on a positively identified APC may receive LED
// feedback. Keyboard events never feed back into the device.
void panelEvent(uint8_t idx, const uint8_t* pkt) {
    if (idx != panel || pkt[0] >> 4 != 1 || pkt[2] >= 40)
        return;
    const unsigned op = pkt[1] & 0xf0;
    if (op != 0x90 && op != 0x80)
        return;
    ++apcRx;
    uint8_t color = op == 0x90 && pkt[3] ? 5 : 0;
    uint8_t light[4] = {0x19, 0x96, pkt[2], color};
    if (tuh_midi_packet_write(idx, light)) {
        ++apcTx;
        tuh_midi_write_flush(idx);
    } else
        ++drops;
}
} // namespace
extern "C" {
uint8_t const* tud_descriptor_device_cb() {
    return device_bytes;
}
uint8_t const* tud_descriptor_configuration_cb(uint8_t) {
    return desc_fs_configuration;
}
uint16_t const* tud_descriptor_string_cb(uint8_t id, uint16_t) {
    static uint16_t chars[32];
    if (id >= sizeof(string_desc_arr) / sizeof(*string_desc_arr))
        return nullptr;
    char serial[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
    size_t n = 1;
    if (!id)
        chars[1] = 0x409;
    else {
        const char* s = string_desc_arr[id];
        if (id == 3) {
            pico_get_unique_board_id_string(serial, sizeof serial);
            s = serial;
        }
        n = strlen(s);
        for (size_t i = 0; i < n; ++i)
            chars[i + 1] = s[i];
    }
    chars[0] = (3 << 8) | (n * 2 + 2);
    return chars;
}
bool tud_audio_get_req_entity_cb(uint8_t port, tusb_control_request_t const* req) {
    ++clockReads;
    if ((req->wIndex >> 8) != MM_CLOCK)
        return false;
    uint32_t rate = 48000;
    uint8_t range[] = {1, 0, 128, 187, 0, 0, 128, 187, 0, 0, 0, 0, 0, 0}, valid = 1;
    if (req->wValue == 0x100 && req->bRequest == 1)
        return tud_audio_buffer_and_schedule_control_xfer(port, req, &rate, 4);
    if (req->wValue == 0x100 && req->bRequest == 2)
        return tud_audio_buffer_and_schedule_control_xfer(port, req, range, 14);
    if (req->wValue == 0x200 && req->bRequest == 1)
        return tud_audio_buffer_and_schedule_control_xfer(port, req, &valid, 1);
    return false;
}
void tud_audio_feedback_params_cb(uint8_t, uint8_t, audio_feedback_params_t* params) {
    params->sample_freq = 48000;
    params->method = AUDIO_FEEDBACK_METHOD_DISABLED;
}
// Digital silence only. No amp, PDM, I2S, ADC, SD or audio monitor.
bool tud_audio_set_itf_cb(uint8_t, tusb_control_request_t const* req) {
    static const int16_t zero[96]{};
    if (req->wValue && req->wIndex == MM_CAPTURE)
        tud_audio_write(zero, sizeof zero);
    if (req->wValue && req->wIndex == MM_PLAYBACK)
        tud_audio_n_fb_set(0, 48000 / 1000u << 16);
    return true;
}
bool tud_audio_tx_done_isr(uint8_t, uint16_t n, uint8_t, uint8_t, uint8_t) {
    static const int16_t zero[96]{};
    capture.record(n, tud_audio_write(zero, sizeof zero) == sizeof zero);
    return true;
}
bool tud_audio_rx_done_isr(uint8_t, uint16_t n, uint8_t, uint8_t, uint8_t) {
    uint8_t discard[MM_MAX_PACKET];
    playback.record(n, tud_audio_read(discard, sizeof discard) == n);
    return true;
}
void tud_mount_cb() {
    pico_drive_mount();
}
void tud_cdc_line_state_cb(uint8_t, bool dtr, bool) {
    if (!dtr) {
        used = 0;
        echoEnabled = false;
    }
}
void tuh_midi_mount_cb(uint8_t idx, const tuh_midi_mount_cb_t* it) {
    uint16_t vid, pid;
    if (panel == 0xff && it->rx_cable_count >= 2 && it->tx_cable_count >= 2 &&
        tuh_vid_pid_get(it->daddr, &vid, &pid) && vid == 0x09e8 && pid == 0x004e)
        panel = idx;
}
void tuh_midi_umount_cb(uint8_t idx) {
    if (panel == idx)
        panel = 0xff;
}
void tuh_midi_rx_cb(uint8_t idx, uint32_t) {
    uint8_t pkt[4];
    while (tuh_midi_packet_read(idx, pkt))
        panelEvent(idx, pkt);
}
void tuh_midi_tx_cb(uint8_t idx, uint32_t n) {
    if (idx == panel)
        apcDone += n;
}
}

int main() {
    if (!(watchdog_hw->ctrl & WATCHDOG_CTRL_ENABLE_BITS))
        rom_reset_usb_boot(0, 0);
    pico_get_unique_board_id_string(uid, sizeof uid);
    boot = rom_get_last_boot_type();
    gpio_init(27);
    gpio_set_dir(27, GPIO_IN);
    gpio_pull_up(27);
    for (int i = 0; i < 16; ++i) {
        busy_wait_us_32(500);
        high += gpio_get(27);
    }
    mode = roles::choose(high, 16, boot == BOOT_TYPE_NORMAL,
                         (boot == BOOT_TYPE_NORMAL && watchdog_caused_reboot()));
    if (mode == Mode::Recovery)
        rom_reset_usb_boot(0, 0);
    tusb_rhport_init_t host{TUSB_ROLE_HOST, TUSB_SPEED_FULL};
    if (device()) {
        set_sys_clock_khz(120000, true);
        tusb_rhport_init_t dev{TUSB_ROLE_DEVICE, TUSB_SPEED_FULL};
        pio_usb_configuration_t cfg = PIO_USB_DEFAULT_CONFIG;
        cfg.pin_dp = 16;
        cfg.tx_ch = 7;
        if (!tusb_init(0, &dev) || !tuh_configure(1, TUH_CFGID_RPI_PIO_USB_CONFIGURATION, &cfg))
            rom_reset_usb_boot(0, 0);
    }
    if (!tusb_init(activeHost(), &host))
        rom_reset_usb_boot(0, 0);
    lastChange = time_us_32();
    for (;;) {
        if (device()) {
            tud_task_ext(0, false);
            if (tud_mounted()) {
                serial();
                midi();
            }
        }
        tuh_task_ext(0, false);
        ++loops;
        auto f = hostFrame();
        if (f != lastFrame) {
            lastFrame = f;
            lastChange = time_us_32();
        }
        const bool ok = !device() || (tud_mounted() && time_us_64() < lease);
        if (ok && time_us_32() - lastChange < 50000)
            watchdog_hw->load = guardMs * 1000;
    }
}
