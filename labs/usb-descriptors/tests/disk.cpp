#include "../pico-drive/disk.cpp"
#include <cassert>
#include <cstdio>
int main() {
    pico_drive_mount();
    uint32_t count;
    uint16_t size;
    tud_msc_capacity_cb(0, &count, &size);
    assert(count == 768 && size == 512);
    uint8_t sector[512];
    assert(tud_msc_read10_cb(0, 0, 0, sector, 512) == 512);
    assert(sector[510] == 85 && sector[511] == 170);
    assert(tud_msc_read10_cb(0, 7, 32, sector, 11) == 11);
    assert(!memcmp(sector, "START   HTM", 11));
    assert(!tud_msc_is_writable_cb(0));
    assert(tud_msc_write10_cb(0, 9, 0, sector, 512) < 0);
    assert(tud_msc_read10_cb(0, 9, 0, sector, 512) == 512);
    assert(!memcmp(sector, "<!doctype html>", 15));
    assert(tud_msc_read10_cb(0, 767, 0, sector, 512) == 512 && !sector[0]);
    assert(tud_msc_read10_cb(0, 768, 0, sector, 4) < 0);
    assert(tud_msc_read10_cb(0, 0, 511, sector, 2) < 0);
    assert(tud_msc_read10_cb(0, 0, UINT32_MAX, sector, 2) < 0);
    assert(tud_msc_start_stop_cb(0, 0, false, true));
    assert(!tud_msc_test_unit_ready_cb(0));
    assert(tud_msc_start_stop_cb(0, 0, true, true));
    assert(tud_msc_test_unit_ready_cb(0));
    auto disk = fopen("build/drive_image.img", "rb");
    assert(disk);
    for (unsigned i = 0; i < count; ++i) {
        uint8_t expected[512];
        assert(fread(expected, 1, 512, disk) == 512);
        assert(tud_msc_read10_cb(0, i, 0, sector, 127) == 127);
        assert(tud_msc_read10_cb(0, i, 127, sector + 127, 385) == 385);
        assert(!memcmp(expected, sector, 512));
    }
    fclose(disk);
    puts("read-only storage passed");
}
