// SDHC/SDXC SPI transport for ChaN's FatFs in the SDK. No card format or partition writes.
#include "ff.h"
#include "diskio.h"
namespace card {
static uint hz, clock_rate, failed;
static bool ready;
static uint first_writable = UINT32_MAX;
static uint address, response, sum, expected, signature, type, start_sector, reads;
static uint8_t x(uint8_t v = 255) {
    uint8_t r;
    spi_write_read_blocking(spi1, &v, &r, 1);
    return r;
}
static void drop() {
    gpio_put(yd::sd_cs, 1);
    x();
}
static bool wait(uint8_t token, uint timeout = 300000) {
    uint start = time_us_32();
    do {
        if (x() == token)
            return true;
        poll();
    } while (time_us_32() - start < timeout);
    return false;
}
static uint cmd(uint index, uint32_t arg = 0) {
    failed = index;
    drop();
    gpio_put(yd::sd_cs, 0);
    if (!wait(255, 20000))
        return 255;
    uint8_t crc = 0;
    for (uint v : std::initializer_list<uint32_t>{0x40u | index, arg >> 24, arg >> 16, arg >> 8, arg}) {
        x(v);
        crc ^= uint8_t(v);
        for (int j = 0; j < 8; ++j)
            crc = (crc << 1) ^ ((crc & 128) ? 0x12 : 0);
    }
    x(crc | 1);
    for (int i = 0; i < 16; ++i) {
        uint r = x();
        if (!(r & 128))
            return r;
    }
    return 255;
}
static uint ocr, stat_r, blocklen, csd;
static bool init() {
    gpio_init(yd::sd_cs);
    gpio_put(yd::sd_cs, 1);
    gpio_set_dir(yd::sd_cs, GPIO_OUT);
    spi_init(spi1, 300000);
    for (auto pin : {yd::sd_clk, yd::sd_mosi, yd::sd_miso})
        gpio_set_function(pin, GPIO_FUNC_SPI);
    gpio_pull_up(yd::sd_miso);
    busy_wait_ms(2);
    for (int i = 0; i < 12; i++)
        x();
    uint n = 10;
    while (cmd(0) != 1 && --n)
        busy_wait_ms(1);
    if (!n || cmd(8, 0x1aa) != 1)
        return false;
    x();
    x();
    if (x() != 1 || x() != 0xaa)
        return false;
    uint start = time_us_32();
    do {
        if (cmd(55) > 1)
            return false;
        if (!cmd(41, 1u << 30))
            break;
        if (time_us_32() - start > 1200000)
            return false;
        busy_wait_ms(2);
        card::poll();
    } while (true);
    if (cmd(58))
        return false;
    ocr = 0;
    for (int i = 0; i < 4; i++)
        ocr = (ocr << 8) | x();
    stat_r = cmd(13) << 8;
    stat_r |= x();
    if (stat_r || !(ocr & 0x40000000))
        return false;
    blocklen = cmd(16, 512);
    csd = cmd(9);
    if (!csd && wait(0xfe)) {
        for (int i = 0; i < 18; i++)
            x();
    }
    drop();
    clock_rate = spi_set_baudrate(spi1, hz);
    return true;
}
static uint crc16(const uint8_t *data, uint length) {
    uint crc = 0;
    for (uint i = 0; i < length; ++i) {
        crc ^= data[i] << 8;
        for (int j = 0; j < 8; j++)
            crc = (crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0);
    }
    return crc & 65535;
}
static bool read(uint lba, uint8_t *data) {
    address = lba;
    response = cmd(17, lba);
    ++reads;
    if (response || !wait(0xfe))
        return false;
    spi_read_blocking(spi1, 255, data, 512);
    expected = x() << 8;
    expected |= x();
    sum = crc16(data, 512);
    if (!lba) {
        signature = (data[510] << 8) | data[511];
        type = data[450];
        memcpy(&start_sector, data + 454, 4);
    }
    return expected == sum;
}
static bool write(uint lba, const uint8_t *data) {
    if (first_writable == UINT32_MAX || lba < first_writable || cmd(24, lba))
        return false;
    x();
    x(0xfe);
    spi_write_blocking(spi1, data, 512);
    uint crc = crc16(data, 512);
    x(crc >> 8);
    x(crc);
    return (x() & 31) == 5 && wait(255, 1500000);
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
extern "C" DRESULT disk_ioctl(BYTE d, BYTE c, void *) {
    if (disk_status(d))
        return RES_NOTRDY;
    if (c != CTRL_SYNC)
        return RES_PARERR;
    return RES_OK; // every sector waits for busy release
}
extern "C" DRESULT disk_read(BYTE d, BYTE *data, LBA_t lba, UINT count) {
    if (disk_status(d))
        return RES_NOTRDY;
    for (UINT i = 0; i < count; ++i) {
        card::poll();
        bool ok = card::read(lba + i, data + 512 * i);
        card::drop();
        if (!ok)
            return RES_ERROR;
    }
    return RES_OK;
}
extern "C" DRESULT disk_write(BYTE d, const BYTE *data, LBA_t lba, UINT count) {
    if (disk_status(d))
        return RES_NOTRDY;
    for (UINT i = 0; i < count; ++i) {
        card::poll();
        bool ok = card::write(lba + i, data + 512 * i);
        card::drop();
        if (!ok)
            return RES_ERROR;
    }
    return RES_OK;
}
