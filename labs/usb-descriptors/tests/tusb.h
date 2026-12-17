// Minimal host stand-in for the three SCSI errors used by the synthetic disk.
#pragma once
#include <cstdint>
enum { SCSI_SENSE_ILLEGAL_REQUEST = 5, SCSI_SENSE_NOT_READY = 2, SCSI_SENSE_DATA_PROTECT = 7 };
inline void tud_msc_set_sense(uint8_t, uint8_t, uint8_t, uint8_t) {}
