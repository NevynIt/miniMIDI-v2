#ifndef PCM1D_NATIVE_HOOKS_H
#define PCM1D_NATIVE_HOOKS_H

#include "device/dcd.h"
#include "withdraw.h"

enum { PCM1D_AS=1, PCM1D_STALL=0, PCM1D_ACK=1, PCM1D_CLASS=2 };
uint32_t p1d_native_guard_begin(void);
void p1d_native_guard_end(uint32_t);
bool p1d_native_submit(uint16_t len, uint16_t mps, bool active);
void p1d_native_bank_published(uint32_t ep_ctrl, uint32_t buf_ctrl, uint16_t first);
bool p1d_native_publish_ok(void);
bool p1d_native_pre_bank(void);
bool p1d_hw_quiet(void);
bool p1d_native_retire_guard(void);
uint32_t p1d_native_irq_begin(void);
void p1d_native_irq_unclear(void);
void p1d_native_queue(const dcd_event_t *, bool, bool);
bool p1d_native_consume_begin(const dcd_event_t *);
void p1d_native_consume_end(bool);
void p1d_native_bus_reset(void);
uint32_t p1d_native_setup(bool coherent);
unsigned p1d_native_set_prepare(const tusb_control_request_t *, uint32_t setup_tag, uint8_t cfg);
void p1d_native_set_finished(bool ok);
bool p1d_native_audio_final(const tusb_control_request_t *, uint8_t actual_alt, uint8_t ep_in,
                            uint8_t ep_in_as, uint16_t fifo_count);
void p1d_native_audio_status(const tusb_control_request_t *, bool submitted);

/* Exact sole-EP helpers in the private RP2040 DCD, locked callers only. */
uint32_t p1d_dcd_owner_flags(void);
bool p1d_dcd_read_p0(uint8_t out[WD_BYTES]);
bool p1d_dcd_clear_held(uint32_t old_ep, uint32_t old_bank);
void p1d_usbd_sample(struct wd_sample *);
bool p1d_usbd_retire_owner(uint32_t setup_tag);

#endif
