#include "../firmware/disk.cpp"
#include <cassert>
#include <cstdio>
int main() {
    init_disk();
    uint32_t count;
    uint16_t size;
    tud_msc_capacity_cb(0, &count, &size);
    assert(count == 64 && size == 512);
    uint8_t sector[512];
    assert(tud_msc_read10_cb(0, 0, 0, sector, 512) == 512);
    assert(sector[510] == 85 && sector[511] == 170);
    assert(tud_msc_read10_cb(0, 2, 32, sector, 11) == 11);
    assert(!memcmp(sector, "README  TXT", 11));
    assert(!tud_msc_is_writable_cb(0));
    assert(tud_msc_write10_cb(0, 3, 0, sector, 512) < 0);
    assert(tud_msc_read10_cb(0, 3, 0, sector, 512) == 512);
    assert(!memcmp(sector, "miniMIDI USB lab", 16));
    assert(tud_msc_read10_cb(0, 63, 0, sector, 512) == 512 && !sector[0]);
    assert(tud_msc_read10_cb(0, 64, 0, sector, 4) < 0);
    assert(tud_msc_read10_cb(0, 0, 511, sector, 2) < 0);
    assert(tud_msc_read10_cb(0, 0, UINT32_MAX, sector, 2) < 0);
    assert(tud_msc_start_stop_cb(0, 0, false, true));
    assert(!tud_msc_test_unit_ready_cb(0));
    assert(tud_msc_start_stop_cb(0, 0, true, true));
    assert(tud_msc_test_unit_ready_cb(0));
    puts("read-only storage passed");
}
