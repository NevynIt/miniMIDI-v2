// Device-only CDC. The ROM watchdog remains armed even when the main loop stops.
#include "boot/picoboot_constants.h"
#include "hardware/clocks.h"
#include "hardware/structs/watchdog.h"
#include "hardware/sync.h"
#include "pico/bootrom.h"
#include "pico/runtime.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "tusb.h"
#include <cstdio>
#include <cstring>

static_assert(PICO_RP2350 && !PICO_RP2350A);
static_assert(!CFG_TUD_AUDIO && !CFG_TUD_MIDI && !CFG_TUD_MSC && !CFG_TUH_ENABLED);
namespace {
constexpr unsigned guardMs = 10000;
static_assert(guardMs * 1000 <= WATCHDOG_LOAD_BITS);
void recovery() {
    // The ROM sets up a timed BOOTSEL reboot, including its own scratch registers.
    // watchdog_enable() would overwrite that destination. Never call it.
    if (rom_reboot(REBOOT2_FLAG_REBOOT_TYPE_BOOTSEL, guardMs, 0, 0) != 0 ||
        !(watchdog_hw->ctrl & WATCHDOG_CTRL_ENABLE_BITS))
        rom_reset_usb_boot(0, 0);
}
// After optional global ROM init, before peripheral resets, PLLs, USB and constructors.
PICO_RUNTIME_INIT_FUNC(recovery, "00080");

char uid[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
constexpr tusb_desc_device_t device = {sizeof(tusb_desc_device_t),
                                       TUSB_DESC_DEVICE,
                                       0x0200,
                                       TUSB_CLASS_MISC,
                                       MISC_SUBCLASS_COMMON,
                                       MISC_PROTOCOL_IAD,
                                       64,
                                       0x2e8a,
                                       0x0009,
                                       0x0133,
                                       1,
                                       2,
                                       3,
                                       1};
constexpr uint8_t config[] = {
    TUD_CONFIG_DESCRIPTOR(1, 2, 0, TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN, 0, 100),
    TUD_CDC_DESCRIPTOR(0, 0, 0x81, 8, 0x02, 0x82, 64)};
} // namespace

extern "C" uint8_t const *tud_descriptor_device_cb() {
    return reinterpret_cast<const uint8_t *>(&device);
}
extern "C" uint8_t const *tud_descriptor_configuration_cb(uint8_t) { return config; }
extern "C" uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t) {
    static uint16_t buf[32];
    const char *names[] = {"", "miniMIDI", "miniMIDI R33", uid};
    if (index >= 4)
        return nullptr;
    unsigned n = 0;
    if (!index)
        buf[++n] = 0x0409;
    else
        for (const char *p = names[index]; *p && n < 31; ++p)
            buf[++n] = uint8_t(*p);
    buf[0] = uint16_t(0x0302 + 2 * n);
    return buf;
}

void reply(const char *s) {
    tud_cdc_write_str(s);
    tud_cdc_write_flush();
}
void drain() {
    auto t = time_us_32();
    while (time_us_32() - t < 50000)
        tud_task_ext(0, false);
}

#if R33_WORK
void take(unsigned mhz, unsigned width);
void dump(bool timing);
// The only place refreshing the ROM countdown is healthy main-loop progress.
// The runner and the bounded dump never refresh it.
void transmit(const void *p, unsigned bytes) {
    auto begin = time_us_32();
    auto src = static_cast<const uint8_t *>(p);
    while (bytes && time_us_32() - begin < 4000000 && tud_cdc_connected()) {
        tud_task_ext(0, false);
        unsigned n = tud_cdc_write(src, bytes);
        tud_cdc_write_flush();
        src += n;
        bytes -= n;
    }
}
#endif

namespace {
bool confirmed;
char line[64];
unsigned used;
void reboot() {
    reply("R33 BOOTSEL\n");
    drain();
    rom_reset_usb_boot(0, 0);
}
void command(const char *cmd) {
    if (!strcmp(cmd, "INFO")) {
        char msg[180];
        snprintf(msg, sizeof msg, "R33 uid=%s image=%s hz=%u guard_us=%u confirmed=%u\n", uid,
                 R33_NAME, clock_get_hz(clk_sys),
                 unsigned(watchdog_hw->ctrl & WATCHDOG_CTRL_TIME_BITS), unsigned(confirmed));
        reply(msg);
        return;
    }
#if R33_WORK
    if (!strcmp(cmd, "KEEP")) {
        confirmed = true;
        reply("R33 KEEP\n");
        return;
    }
    if (confirmed && !strcmp(cmd, "TIMING"))
        return dump(true);
    if (confirmed && !strcmp(cmd, "CAPTURE"))
        return dump(false);
    if (confirmed && strlen(cmd) == 10 && !strncmp(cmd, "RUN ", 4) && cmd[7] == ' ' &&
        cmd[8] >= '0' && cmd[8] <= '9' && cmd[9] >= '0' && cmd[9] <= '9') {
        unsigned voices = (cmd[8] - '0') * 10 + cmd[9] - '0';
        if (voices % 3 == 0 && (!strncmp(cmd + 4, "120", 3) || !strncmp(cmd + 4, "150", 3)))
            return take(cmd[5] == '2' ? 120 : 150, voices / 3);
    }
#else
    if (!strcmp(cmd, "STALL")) {
        reply("R33 STALL\n");
        drain();
        (void)save_and_disable_interrupts();
        for (;;)
            __asm volatile("nop");
    }
#endif
    reply("R33 ERR\n");
}
// One complete line, including during a take. No recursive measurements.
bool service(bool running) {
    tud_task_ext(0, false);
    for (unsigned j = 0; j < 64 && tud_cdc_available(); ++j) {
        int c = tud_cdc_read_char();
        if (c == '\r' || c == '\n') {
            if (used && used < sizeof line) {
                line[used] = 0;
                used = 0;
                if (!strcmp(line, "BOOTSEL"))
                    reboot();
                if (running)
                    return strcmp(line, "STOP") != 0;
                command(line);
                break;
            }
            used = 0;
        } else if (c < 32 || c > 126)
            used = sizeof line;
        else if (used < sizeof line)
            line[used++] = char(c);
    }
    return true;
}
} // namespace
bool service_running() { return service(true); }

int main() {
    if (!(watchdog_hw->ctrl & WATCHDOG_CTRL_ENABLE_BITS))
        rom_reset_usb_boot(0, 0);
    pico_get_unique_board_id_string(uid, sizeof uid);
    if (!tusb_init())
        rom_reset_usb_boot(0, 0);
    for (;;) {
        service(false);
#if R33_WORK
        if (confirmed && tud_mounted())
            watchdog_hw->load = guardMs * 1000;
#endif
    }
}
