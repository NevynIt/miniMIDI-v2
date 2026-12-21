#include "tusb.h"
#include <cstring>
#ifdef R88_BOTH
#include "../r88/hooks.hpp"
namespace solo_drive {
#include "solo_drive.h"
}
#endif
namespace {
#include "drive_image.h"
unsigned capacity() {
#ifdef R88_BOTH
    if (r88::solo())
        return solo_drive::sectors;
#endif
    return sectors;
}
bool ejected;
} // namespace
unsigned disk_reads;
void pico_drive_mount() {
    ejected = false;
}
extern "C" {
void tud_msc_inquiry_cb(uint8_t, uint8_t v[8], uint8_t p[16], uint8_t r[4]) {
    memcpy(v, "miniMIDI", 8);
    memcpy(p, "Offline demo    ", 16);
    memcpy(r, "1.00", 4);
}
bool tud_msc_test_unit_ready_cb(uint8_t lun) {
    if (ejected)
        tud_msc_set_sense(lun, SCSI_SENSE_NOT_READY, 0x3a, 0);
    return !ejected;
}
void tud_msc_capacity_cb(uint8_t, uint32_t* n, uint16_t* s) {
    *n = capacity();
    *s = 512;
}
bool tud_msc_start_stop_cb(uint8_t, uint8_t, bool start, bool load) {
    if (load)
        ejected = !start;
    return true;
}
bool tud_msc_is_writable_cb(uint8_t) {
    return false;
}
int32_t tud_msc_read10_cb(uint8_t lun, uint32_t block, uint32_t off, void* out, uint32_t n) {
    if (lun || block >= capacity() || off >= 512 || n > 512 - off || ejected) {
        tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x21, 0);
        return -1;
    }
    const auto pos = block * 512 + off;
    const uint8_t* data = image;
    unsigned length = sizeof image;
#ifdef R88_BOTH
    if (r88::solo()) {
        data = solo_drive::image;
        length = sizeof solo_drive::image;
    }
#endif
    unsigned stored = pos < length ? length - pos : 0;
    if (stored > n)
        stored = n;
    if (stored)
        memcpy(out, data + pos, stored);
    if (stored < n)
        memset(static_cast<uint8_t*>(out) + stored, 0, n - stored);
    ++disk_reads;
    return n;
}
int32_t tud_msc_write10_cb(uint8_t lun, uint32_t, uint32_t, uint8_t*, uint32_t) {
    tud_msc_set_sense(lun, SCSI_SENSE_DATA_PROTECT, 0x27, 0);
    return -1;
}
int32_t tud_msc_scsi_cb(uint8_t lun, uint8_t const cmd[16], void*, uint16_t) {
    if (cmd[0] == 0x1e || cmd[0] == 0x35)
        return 0;
    tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x20, 0);
    return -1;
}
}
