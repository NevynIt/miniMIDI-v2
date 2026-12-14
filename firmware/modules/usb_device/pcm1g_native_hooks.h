#ifndef PCM1G_NATIVE_HOOKS_H
#define PCM1G_NATIVE_HOOKS_H

#include "device/dcd.h"

/* Private merged overlay event ABI: tag namespace is event kind + endpoint. */
#include <stdbool.h>
#include <stdint.h>
enum { PCM1_TRACE_EP=0x81, PCM1_TRACE_AS=1,
       PCM1_TRACE_STALL=0, PCM1_TRACE_ACK=1, PCM1_TRACE_CLASS=2 };
uint32_t p1_native_guard_begin(void);
void p1_native_guard_end(uint32_t);
bool p1_native_submit(uint16_t len, uint16_t mps, bool active);
void p1_native_bank_published(uint32_t ep_ctrl, uint32_t buf_ctrl, uint16_t first);
bool p1_native_publish_ok(void);
bool p1_native_pre_bank(void);
bool p1_native_iso_enter(void);
uint32_t p1_native_irq_begin(void);
void p1_native_irq_incomplete(void);
bool p1_native_consume_begin(bool success, uint32_t len, uint32_t ticket);
void p1_native_consume_end(bool class_ok);
void p1_native_bus_reset(void);
unsigned p1_native_set_prepare(const tusb_control_request_t *, uint8_t cfg);
bool p1_native_set_enter(const tusb_control_request_t *);
void p1_native_set_finished(bool ok, bool activation);

uint32_t p1g_native_lock(void);
void p1g_native_unlock(uint32_t key);
void p1g_native_edge(uint32_t ints, bool setup_held, bool old_ep0);
uint32_t p1g_native_setup(const tusb_control_request_t *, const uint8_t *before, bool coherent);
void p1g_native_publish(uint8_t addr, bool in_data, const volatile uint32_t *reg, uint32_t word);
uint32_t p1g_native_terminal(uint8_t addr, uint32_t bits, bool sole_active, uint32_t word);
bool p1g_native_ep_done(uint32_t tag, bool success);
void p1g_native_queue(const dcd_event_t *, bool in_isr, bool committed);
bool p1g_native_pop(const dcd_event_t *);
void p1g_native_skip(uint32_t);
void p1g_native_dispatch(const dcd_event_t *, uint8_t cfg);
void p1g_native_dispatch_end(bool handled);
bool p1g_native_status_shape(const tusb_control_request_t *);
void p1g_native_begin(const tusb_control_request_t *);
void p1g_native_submit_return(bool ok);
void p1g_native_context(const tusb_control_request_t *, uint8_t ep, xfer_result_t, uint32_t len);
void p1g_native_finish(bool stack_ok, uint8_t cfg);

bool p1g_dcd_ep0_idle(void); /* stock DCD IN/OUT software activity */
bool p1g_native_ep_idle(void); /* also raw pending; caller IRQ-fenced */
bool p1g_native_first_prime(void);

#endif
