#include "tusb.h"
#include <cstring>
// Read-only 32 KiB FAT12 superfloppy. No flash, SD or host storage backing.
namespace {
constexpr unsigned sectors = 64;
constexpr char note[] =
    "miniMIDI USB lab\r\nThis synthetic volume is read-only. Use CDC for diagnostics.\r\n";
bool ejected;
uint8_t image[4][512];
} // namespace
unsigned disk_reads;
void init_disk() {
    auto b = image[0];
    uint8_t boot[] = {0xeb, 0x3c, 0x90, 'm', 'i', 'n',     'i', 'M',  'I', 'D', 'I', 0, 2, 1,
                      1,    0,    1,    16,  0,   sectors, 0,   0xf8, 1,   0,   1,   0, 1, 0};
    memcpy(b, boot, sizeof boot);
    b[38] = 0x29;
    b[39] = 0x44;
    memcpy(b + 43, "MINIMIDI   FAT12   ", 19);
    b[510] = 85;
    b[511] = 170;
    memcpy(image[1], "\xf8\xff\xff\xff\x0f", 5);
    b = image[2];
    memcpy(b, "MINIMIDI   ", 11);
    b[11] = 8;
    b += 32;
    memcpy(b, "README  TXT", 11);
    b[11] = 1;
    b[26] = 2;
    b[28] = sizeof(note) - 1;
    memcpy(image[3], note, sizeof(note) - 1);
}
extern "C" {
void tud_msc_inquiry_cb(uint8_t, uint8_t v[8], uint8_t p[16], uint8_t r[4]) {
    memcpy(v, "miniMIDI", 8);
    memcpy(p, "USB Test Image  ", 16);
    memcpy(r, "1.00", 4);
}
bool tud_msc_test_unit_ready_cb(uint8_t lun) {
    if (ejected)
        tud_msc_set_sense(lun, SCSI_SENSE_NOT_READY, 0x3a, 0);
    return !ejected;
}
void tud_msc_capacity_cb(uint8_t, uint32_t* n, uint16_t* s) {
    *n = sectors;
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
    if (block >= sectors || off >= 512 || n > 512 - off || ejected) {
        tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x21, 0);
        return -1;
    }
    if (block < 4)
        memcpy(out, image[block] + off, n);
    else
        memset(out, 0, n);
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
