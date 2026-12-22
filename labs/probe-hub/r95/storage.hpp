#pragma once
// Read-only SDHC/SDXC check adapted from experiments/card_bus.hpp.
// The argument to CMD17 is always LBA 0. No filesystem, erase or write commands.
#include "hardware/spi.h"
#include <initializer_list>
namespace sd {
constexpr unsigned cs = 13;
static unsigned last, r1, ocr, hz;
static uint8_t x(uint8_t v = 255) {
    uint8_t r;
    spi_write_read_blocking(spi1, &v, &r, 1);
    return r;
}
static void deselect() {
    gpio_put(cs, 1);
    x();
}
static bool wait(unsigned token, unsigned timeout) {
    auto t = time_us_32();
    do {
        if (x() == token)
            return true;
    } while (time_us_32() - t < timeout);
    return false;
}
template <unsigned n> static unsigned cmd(unsigned arg = 0) {
    static_assert(n == 0 || n == 8 || n == 9 || n == 10 || n == 17 || n == 41 || n == 55 || n == 58);
    last = n;
    deselect();
    gpio_put(cs, 0);
    if (!wait(255, 20000))
        return r1 = 255;
    uint8_t crc = 0;
    for (unsigned v : {0x40u | n, arg >> 24, arg >> 16, arg >> 8, arg}) {
        x(v);
        crc ^= v;
        for (int i = 0; i < 8; i++)
            crc = (crc << 1) ^ ((crc & 128) ? 0x12 : 0);
    }
    x(crc | 1);
    for (int i = 0; i < 16; i++)
        if ((r1 = x()) < 128)
            break;
    return r1;
}
template <unsigned n, unsigned N> static bool block(uint8_t (&data)[N]) {
    if (cmd<n>() || !wait(0xfe, 130000))
        return false;
    uint16_t crc = 0;
    for (auto &d : data) {
        d = x();
        crc ^= uint16_t(d) << 8;
        for (int i = 0; i < 8; i++)
            crc = (crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0);
    }
    unsigned actual = x() << 8;
    actual |= x();
    deselect();
    return actual == crc;
}
static unsigned digest(const uint8_t *p, unsigned n) {
    uint32_t v = ~0u;
    while (n--) {
        v ^= *p++;
        for (int i = 0; i < 8; i++)
            v = (v >> 1) ^ ((v & 1) ? 0xedb88320u : 0);
    }
    return ~v;
}
static bool run(char *out, size_t cap) {
    static uint8_t cid[16], csd[16], s[512], t[512];
    gpio_init(cs);
    gpio_put(cs, 1);
    gpio_set_dir(cs, true);
    hz = spi_init(spi1, 125000);
    for (unsigned pin : {10, 11, 12})
        gpio_set_function(pin, GPIO_FUNC_SPI);
    gpio_pull_up(12);
    sleep_ms(3);
    for (int i = 0; i < 12; i++)
        x();
    unsigned tries = 10;
    while (cmd<0>() != 1 && --tries)
        sleep_ms(1);
    if (!tries || cmd<8>(0x1aa) != 1)
        return false;
    x();
    x();
    if (x() != 1 || x() != 0xaa)
        return false;
    auto start = time_us_32();
    do {
        if (cmd<55>() > 1)
            return false;
        if (!cmd<41>(1u << 30))
            break;
        if (time_us_32() - start > 1100000)
            return false;
        sleep_ms(2);
    } while (true);
    if (cmd<58>())
        return false;
    ocr = 0;
    for (int i = 0; i < 4; i++)
        ocr = (ocr << 8) | x();
    if ((ocr >> 30) != 3 || !block<10>(cid) || !block<9>(csd) || (csd[0] >> 6) != 1)
        return false;
    unsigned mib = (1 + (((csd[7] & 63) << 16) | (csd[8] << 8) | csd[9])) / 2;
    watchdog_update();
    if (!block<17>(s))
        return false;
    unsigned fast = spi_set_baudrate(spi1, 3000000);
    if (!block<17>(t) || memcmp(s, t, sizeof s))
        return false;
    snprintf(
        out, cap,
        "SD pass OCR=%08x MID=%02x cid_crc32=%08x MiB=%u LBA0=%08x sig=%02x%02x Hz=%u,%u crc16=4/4 equal=1",
        ocr, cid[0], digest(cid, sizeof cid), mib, digest(s, sizeof s), s[510], s[511], hz, fast);
    return true;
}
static void check_card(char *out, size_t cap) {
    if (!run(out, cap))
        snprintf(out, cap, "SD fail cmd=%u r1=%02x hz=%u", last, r1, hz);
    deselect();
    spi_deinit(spi1);
    for (unsigned pin : {10, 11, 12})
        gpio_deinit(pin);
    gpio_pull_up(cs);
    gpio_set_dir(cs, false);
}
} // namespace sd
