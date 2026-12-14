#ifndef PCM1_NATIVE_HOOKS_H
#define PCM1_NATIVE_HOOKS_H

/* Private diagnostic overlay ABI; keep it independent of TinyUSB headers. */
#include <stdbool.h>
#include <stdint.h>
enum { PCM1_TRACE_EP=0x81, PCM1_TRACE_AS=1,
       PCM1_TRACE_STALL=0, PCM1_TRACE_ACK=1, PCM1_TRACE_CLASS=2 };
uint32_t p1_native_guard_begin(void);
void p1_native_guard_end(uint32_t);
bool p1_native_submit(uint16_t len, uint16_t mps, bool active);
void p1_native_bank_published(uint32_t ep_ctrl, uint32_t buf_ctrl, uint16_t first);
bool p1_native_publish_ok(void);
void p1_native_irq_begin(void);
void p1_native_irq_incomplete(void);
void p1_native_queue(bool enqueued, bool success, uint32_t len);
bool p1_native_consume_begin(bool success, uint32_t len);
void p1_native_consume_end(bool class_ok);
void p1_native_bus_reset(void);
unsigned p1_native_set_prepare(uint8_t bm, uint16_t value, uint16_t index, uint16_t length);
void p1_native_set_finished(bool ok);

#endif
