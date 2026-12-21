#pragma once
#include "hardware/structs/io_bank0.h"
namespace verify {
// Raw pad signal, independent of the PIO-USB input inversion.
static unsigned raw(unsigned pin) {
    return (io_bank0_hw->io[pin].status >> IO_BANK0_GPIO0_STATUS_INFROMPAD_LSB) & 1;
}
static void inputs(char *out, unsigned cap) {
    for (unsigned pin : {16, 17, 18, 19}) {
        gpio_init(pin);
        gpio_pull_down(pin);
        gpio_set_input_enabled(pin, false);
    }
    sleep_ms(25);
    for (unsigned pin : {16, 17, 18, 19})
        gpio_set_input_enabled(pin, true);
    unsigned initial = (gpio_get_all() >> 16) & 15;
    unsigned low = 15, high = 0, events = 0;
    for (unsigned i = 0; i < 2000; i++) {
        unsigned a = raw(16) | (raw(17) << 1) | (raw(18) << 2) | (raw(19) << 3);
        low &= a;
        high |= a;
        events += a != initial;
        busy_wait_us_32(200);
    }
    snprintf(out, cap, "INPUT GP19..16 initial=%x and=%x or=%x changes=%u OE=%x", initial, low, high, events,
             (unsigned)((sio_hw->gpio_oe >> 16) & 15));
}
// Independent SPI mode 0, approx 100 kHz. Only the six fixed CMD0 bytes.
// Bound a mismatch to a single half bit. Never use MISO as an output.
static void reset(char *out, unsigned cap) {
    constexpr unsigned clk = 10, mosi = 11, miso = 12, cs = 13;
    unsigned fault = 0, edges = 0, r = 255;
    auto put = [&](unsigned pin, bool high) {
        if (fault)
            return;
        gpio_put(pin, high);
        gpio_set_dir(pin, true);
        busy_wait_us_32(4);
        if (raw(pin) != high) {
            gpio_set_dir(pin, false);
            fault = pin;
        }
    };
    auto byte = [&](unsigned v) {
        unsigned x = 0;
        for (int i = 7; i >= 0 && !fault; i--) {
            put(mosi, (v >> i) & 1);
            put(clk, 1);
            x = (x << 1) | raw(miso);
            put(clk, 0);
            edges++;
        }
        return x;
    };
    for (unsigned pin : {cs, miso, mosi, clk}) {
        gpio_init(pin);
        gpio_pull_up(pin);
        gpio_set_drive_strength(pin, GPIO_DRIVE_STRENGTH_2MA);
    }
    put(cs, 1);
    put(clk, 0);
    put(mosi, 1);
    sleep_ms(2);
    for (int i = 0; i < 12; i++)
        byte(255);
    put(cs, 0);
    for (auto b : {0x40, 0, 0, 0, 0, 0x95})
        byte(b);
    for (int i = 0; i < 16 && !fault; i++) {
        r = byte(255);
        if (!(r & 128))
            break;
    }
    put(cs, 1);
    byte(255);
    for (unsigned pin : {clk, mosi, cs})
        gpio_set_dir(pin, false);
    snprintf(out, cap, "SD0 r=%02x failed_pin=%u cycles=%u miso=%u", r, fault, edges, raw(miso));
}
} // namespace verify
