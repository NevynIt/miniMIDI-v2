// Read-only adaptation of Probe Hub's experiments/card.hpp. SDHC / SDXC on A.
#pragma once
#include <algorithm>
#include "ff.h"
#include "diskio.h"
#include "hardware/spi.h"
#include "hardware/dma.h"
#include "yd_bench.hpp"
static_assert(FF_FS_READONLY && !FF_USE_MKFS && FF_FS_EXFAT && FF_LFN_UNICODE == 2);
namespace card {
static bool ready, burst = false;
static unsigned speed, status, sectors, reads, failures, worst, command;
static uint16_t crc[256];
static uint8_t x(uint8_t v = 255) {
    uint8_t r;
    spi_write_read_blocking(spi1, &v, &r, 1);
    return r;
}
static void drop() {
    gpio_put(yd::sd_cs, 1);
    x();
}
static bool wait(unsigned token, unsigned timeout = 160000) {
    auto t = time_us_32();
    do {
        if (x() == token)
            return true;
#ifdef R12_USB
        // Keep the digital output running through SD data-token stalls.
        if (time_us_32() - t > 250)
            live::service();
#endif
    } while (time_us_32() - t < timeout);
    return false;
}
template <unsigned Index> static unsigned cmd(uint32_t arg = 0) {
    static_assert(Index == 0 || Index == 8 || Index == 9 || Index == 10 || Index == 13 || Index == 17 ||
                  Index == 18 || Index == 41 || Index == 55 || Index == 58);
    command = Index;
    drop();
    gpio_put(yd::sd_cs, 0);
    if (!wait(255, 20000))
        return 255;
    uint8_t crc7 = 0;
    for (uint32_t v :
         std::initializer_list<uint32_t>{0x40u | Index, arg >> 24, arg >> 16, arg >> 8, arg}) {
        x(v);
        crc7 ^= uint8_t(v);
        for (int j = 0; j < 8; j++)
            crc7 = (crc7 << 1) ^ ((crc7 & 128) ? 0x12 : 0);
    }
    x(crc7 | 1);
    for (int i = 0; i < 16; ++i) {
        auto r = x();
        if (!(r & 128))
            return r;
    }
    return 255;
}
#include "dma.hpp"
static bool block(uint8_t *dst, unsigned n) {
#ifdef R12_USB
    live::service();
#endif
    if (!wait(0xfe))
        return false;
    if (n == 512 && useDma)
        return receivePage(dst);
    spi_read_blocking(spi1, 255, dst, n);
    unsigned sum = 0;
    for (unsigned i = 0; i < n; ++i)
        sum = uint16_t((sum << 8) ^ crc[(sum >> 8) ^ dst[i]]);
    unsigned hi = x();
    return sum == ((hi << 8) | x());
}
static uint8_t cid[16];
// End an SDHC multi-block read with CMD12 while CS stays asserted.
static bool finishRead() {
    x(0x4c);
    x(0);
    x(0);
    x(0);
    x(0);
    x(0x61);
    x();
    for (unsigned n = 0; n < 16; n++) {
        auto r = x();
        if (!(r & 128))
            return !r && wait(255);
    }
    return false;
}
static bool init() {
    for (int i = 0; i < 256; ++i) {
        uint16_t v = i << 8;
        for (int j = 0; j < 8; ++j)
            v = (v << 1) ^ (v & 0x8000 ? 0x1021 : 0);
        crc[i] = v;
    }
    gpio_init(yd::sd_cs);
    gpio_put(yd::sd_cs, 1);
    gpio_set_dir(yd::sd_cs, GPIO_OUT);
    spi_init(spi1, 300000);
    for (auto pin : {yd::sd_clk, yd::sd_mosi, yd::sd_miso})
        gpio_set_function(pin, GPIO_FUNC_SPI);
    gpio_pull_up(yd::sd_miso);
    busy_wait_ms(3);
    for (int i = 0; i < 12; ++i)
        x();
    unsigned n = 10;
    while (cmd<0>() != 1 && --n)
        busy_wait_ms(1);
    if (!n || cmd<8>(0x1aa) != 1)
        return false;
    x();
    x();
    if (x() != 1 || x() != 0xaa)
        return false;
    auto t = time_us_32();
    do {
        if (cmd<55>() > 1)
            return false;
        if (!cmd<41>(1u << 30))
            break;
        if (time_us_32() - t > 1200000)
            return false;
        busy_wait_ms(2);
    } while (true);
    if (cmd<58>())
        return false;
    auto flags = x();
    x();
    x();
    x();
    status = cmd<13>() << 8;
    status |= x();
    if (status || (flags & 0xc0) != 0xc0)
        return false;
    uint8_t csd[16];
    if (cmd<10>() || !block(cid, 16) || cmd<9>() || !block(csd, 16) || (csd[0] >> 6) != 1)
        return false;
    sectors = ((((csd[7] & 63) << 16) | (csd[8] << 8) | csd[9]) + 1u) * 1024;
    drop();
    speed = spi_set_baudrate(spi1, 12500000);
    return sectors != 0;
}
} // namespace card
extern "C" DSTATUS disk_status(BYTE d) { return !d && card::ready ? 0 : STA_NOINIT; }
extern "C" DSTATUS disk_initialize(BYTE d) {
    if (!d) {
        card::ready = card::init();
        card::drop();
    }
    return disk_status(d);
}
extern "C" DRESULT disk_ioctl(BYTE, BYTE, void *) { return RES_PARERR; }
extern "C" DRESULT disk_read(BYTE d, BYTE *data, LBA_t lba, UINT count) {
    if (disk_status(d) || lba >= card::sectors || count > card::sectors - lba)
        return RES_NOTRDY;
    if (card::burst && count > 1) {
        // No wider than the bounded, already validated FatFs or extent request.
        auto t = time_us_32();
        bool started = !card::cmd<18>(lba);
        bool ok = started;
        for (unsigned i = 0; i < count && ok; i++) {
            ok = card::block(data + i * 512, 512);
            auto now = time_us_32();
            if (ok)
                card::reads++;
            card::worst = std::max(card::worst, unsigned(now - t));
            t = now;
        }
        if (started && !card::finishRead())
            ok = false;
        card::drop();
        if (!ok) {
            card::failures++;
            card::ready = false;
            return RES_ERROR;
        }
        return RES_OK;
    }
    for (unsigned i = 0; i < count; ++i) {
        auto t = time_us_32();
        bool ok = !card::cmd<17>(lba + i) && card::block(data + i * 512, 512);
        card::drop();
        auto elapsed = time_us_32() - t;
        if (elapsed > card::worst)
            card::worst = elapsed;
        if (!ok) {
            card::failures++;
            card::ready = false;
            return RES_ERROR;
        }
        card::reads++;
    }
    return RES_OK;
}
