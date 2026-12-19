namespace card {
static void poll() {
    if (tdm::rate)
        tdm::service();
}
} // namespace card
#include "card_bus.hpp"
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
    first_writable = 1;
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
