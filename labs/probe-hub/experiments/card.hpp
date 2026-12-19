// SDHC/SDXC SPI transport for ChaN's FatFs in the SDK. No card format or partition writes.
#include "ff.h"
#include "diskio.h"
namespace card {
static uint hz, clock_rate, failed;
static bool ready;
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
        if (tdm::rate)
            tdm::service();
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
        tdm::service();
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
static bool read(uint lba, uint8_t *data) {
    address = lba;
    response = cmd(17, lba);
    ++reads;
    if (response || !wait(0xfe))
        return false;
    spi_read_blocking(spi1, 255, data, 512);
    expected = x() << 8;
    expected |= x();
    sum = 0;
    for (uint i = 0; i < 512; i++) {
        sum ^= data[i] << 8;
        for (int j = 0; j < 8; j++)
            sum = (sum << 1) ^ ((sum & 0x8000) ? 0x1021 : 0);
    }
    sum &= 65535;
    if (!lba) {
        signature = (data[510] << 8) | data[511];
        type = data[450];
        memcpy(&start_sector, data + 454, 4);
    }
    return expected == sum;
}
static bool write(uint lba, const uint8_t *data) {
    if (cmd(24, lba))
        return false;
    x();
    x(0xfe);
    spi_write_blocking(spi1, data, 512);
    x();
    x();
    return (x() & 31) == 5 && wait(255);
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
        tdm::service();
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
        tdm::service();
        bool ok = card::write(lba + i, data + 512 * i);
        card::drop();
        if (!ok)
            return RES_ERROR;
    }
    return RES_OK;
}
namespace card {
static FATFS fs;
static FIL file;
static uint8_t block[4096];
static uint latencies[1024];
static int compare(const void *p, const void *q) { return int(*(const uint *)p) - int(*(const uint *)q); }
static uint8_t pattern(uint k) { return uint8_t((k * 1337u) ^ (k >> 8) ^ (k >> 16)); }
static void test(uint khz, uint bytes, uint flush) {
    if (khz < 400 || khz > 15000 || (bytes != 512 && bytes != 4096) || !flush)
        return reply("ERR args");
    hz = khz * 1000;
    reads = 0;
    constexpr uint total = 512 * 1024;
    const char *path = "0:/PH-TEST.BIN";
    uint n = total / bytes, nw, bad = 0;
    FRESULT r;
    auto err = [](const char *where, int code) {
        f_mount(nullptr, "0:", 0);
        reply("SD error=%s fr=%d cmd=%u lba=%u r=%02x crc=%04x/%04x sig=%04x type=%02x start=%u reads=%u "
              "ocr=%08x stat=%04x blk=%u csd=%u",
              where, code, failed, address, response, sum, expected, signature, type, start_sector, reads,
              ocr, stat_r, blocklen, csd);
    };
    if ((r = f_mount(&fs, "0:", 1)))
        return err("mount", r);
    if ((r = f_open(&file, path, FA_CREATE_NEW | FA_WRITE)))
        return err("open", r);
    uint start = time_us_32();
    for (uint i = 0; i < n; ++i) {
        for (uint k = 0; k < bytes; k++)
            block[k] = pattern(i * bytes + k);
        uint t = time_us_32();
        if ((r = f_write(&file, block, bytes, &nw)) || nw != bytes)
            return err("write", r);
        if (((i + 1) % flush == 0 || i + 1 == n) && (r = f_sync(&file)))
            return err("sync", r);
        latencies[i] = time_us_32() - t;
    }
    if ((r = f_close(&file)))
        return err("close", r);
    uint elapsed = time_us_32() - start;
    f_mount(nullptr, "0:", 0);
    if ((r = f_mount(&fs, "0:", 1)))
        return err("remount", r);
    if ((r = f_open(&file, path, FA_READ)))
        return err("reopen", r);
    start = time_us_32();
    for (uint i = 0; i < n; ++i) {
        if ((r = f_read(&file, block, bytes, &nw)) || nw != bytes)
            return err("read", r);
        for (uint k = 0; k < bytes; ++k)
            bad += block[k] != pattern(i * bytes + k);
    }
    uint rd = time_us_32() - start;
    if ((r = f_close(&file)))
        return err("read-close", r);
    if (!bad && (r = f_unlink(path)))
        return err("cleanup", r);
    f_mount(nullptr, "0:", 0);
    qsort(latencies, n, sizeof(uint), compare);
    reply("SD hz=%u bytes=%u block=%u flush=%u write_us=%u read_us=%u p99_us=%u max_us=%u bad=%u", clock_rate,
          total, bytes, flush, elapsed, rd, latencies[(n * 99 + 99) / 100 - 1], latencies[n - 1], bad);
}
} // namespace card
