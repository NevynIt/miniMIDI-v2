#ifndef MINIMIDI_SLICE1_FAKE_H
#define MINIMIDI_SLICE1_FAKE_H
#include "slice1.h"
#include <stddef.h>
/* Host-test side only; provided by the Device fake backend, NOT a target API.
   Call after successful Device init. No call invokes Router directly. */
void mm1_fake_configure(mm1_device *); /* schedule configure before subsequent injected data */
void mm1_fake_loss(mm1_device *);      /* schedule loss in order, even before next pump */
void mm1_fake_tx_block(mm1_device *, bool blocked); /* model MIDI packet path FULL */
bool mm1_fake_put_midi(mm1_device *, const uint8_t packet[4]); /* enqueue exactly one packet */
bool mm1_fake_take_midi(mm1_device *, uint8_t packet[4]);      /* pop one available packet */
size_t mm1_fake_put_cdc(mm1_device *, const uint8_t *bytes, size_t count);
size_t mm1_fake_take_cdc(mm1_device *, uint8_t *out, size_t max_count);
#endif
