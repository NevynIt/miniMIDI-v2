#ifndef MM2_DIAG_FAKE_H
#define MM2_DIAG_FAKE_H
#include "mm2_diag.h"
#include <stddef.h>
/* Host-only backend. No member here may be linked into native. All functions use
   copied bytes / ordered scripted observations, no direct Router calls. */
void mm2_fake_advance_us(mm2_device *, uint64_t delta);
void mm2_fake_reset_queued(mm2_device *); /* enqueue edge; does NOT apply reset */
void mm2_fake_reset_processed(mm2_device *); /* scripted class/FIFO reset; no config yet */
void mm2_fake_configure(mm2_device *); /* stack-observed fresh nonzero configuration */
bool mm2_fake_put_midi(mm2_device *, const uint8_t packet[4]);
bool mm2_fake_take_midi(mm2_device *, uint8_t packet[4]);
size_t mm2_fake_put_cdc(mm2_device *, const uint8_t *p, size_t n);
size_t mm2_fake_take_cdc(mm2_device *, uint8_t *p, size_t n);
#endif
