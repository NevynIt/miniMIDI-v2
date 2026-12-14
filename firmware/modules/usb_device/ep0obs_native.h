#ifndef EP0OBS_NATIVE_H
#define EP0OBS_NATIVE_H

/* Internal to one private TinyUSB overlay, not a Device or host API. */
#include "device/dcd.h"
#include "ep0obs_trace.h"

uint32_t ep0obs_native_lock(void);
void ep0obs_native_unlock(uint32_t key);
void ep0obs_native_tick(void);

/* Called only by the single wired RP2040 DCD before hardware clears. */
void ep0obs_native_edge(uint32_t ints, bool setup_held, bool old_ep0);
void ep0obs_native_bad_setup(void);
void ep0obs_native_unfinished(void);
uint32_t ep0obs_native_setup(const tusb_control_request_t *request);
void ep0obs_native_publish(uint8_t addr, bool in_data, const volatile uint32_t *reg, uint32_t word);
uint32_t ep0obs_native_terminal(uint8_t addr, uint32_t bits, bool sole_active, uint32_t word);
bool ep0obs_native_completion_clean(void);

/* Actual queue and foreground boundaries. */
void ep0obs_native_queue(const dcd_event_t *event, bool in_isr, bool committed);
bool ep0obs_native_pop(const dcd_event_t *event);
void ep0obs_native_stage(const dcd_event_t *event, uint8_t cfg);
void ep0obs_native_skip(void);

void ep0obs_native_begin(const tusb_control_request_t *request);
void ep0obs_native_submit_return(bool ok);
void ep0obs_native_context(const tusb_control_request_t *request, uint8_t ep, xfer_result_t result,
                           uint32_t len);
void ep0obs_native_finish(bool stack_ok, uint8_t cfg);

/* Private DCD-local predicate; reads active on both directions. */
bool ep0obs_dcd_idle(void);

#endif
