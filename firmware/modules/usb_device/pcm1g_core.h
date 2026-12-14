#ifndef PCM1_CORE_H
#define PCM1_CORE_H

#include "pcm1_instance.h"
#include <stddef.h>

enum p1_word {
 P1_W_MAGIC, P1_W_TAG, P1_W_TIME_LO, P1_W_TIME_HI, P1_W_RESET, P1_W_MOUNT,
 P1_W_ALT, P1_W_EPOCH, P1_W_FAULT, P1_W_STOP, P1_W_ORD, P1_W_STOP_EPOCH,
 P1_W_N_ARM, P1_W_N_HW, P1_W_N_SW, P1_W_N_CANCEL, P1_W_LAST_IRQ, P1_W_LAST_SW,
 P1_W_REFS, P1_W_AMBIG, P1_W_LIVE,
 P1_W_ENTRY = 28, P1_W_STOP_ORD = 36, P1_W_FENCE_ORD, P1_W_FENCE_OWN,
 P1_W_FENCE_STATUS, P1_W_FENCE_REFS, P1_W_TERMINAL, P1_W_TERMINAL_IRQ,
 P1_W_TERMINAL_SW, P1_W_CANCEL_ACK, P1_W_LATE, P1_W_REFUSE,
 P1_W_START_ORD, P1_W_FIRST_ARM_ORD, P1_W_FIRST_TICKET, P1_W_FIRST_EPOCH,
 P1_W_FIRST_P, P1_W_FIRST_LEN, P1_W_FIRST_BITS, P1_W_FIRST_IRQ, P1_W_FIRST_SW,
 P1_W_FIRST_IRQ_ORD, P1_W_FIRST_SW_ORD, P1_W_STOP_OWN, P1_W_STOP_REFS,
 P1_W_PRELOAD, P1_W_CONFIG, P1_W_RESERVED_0, P1_W_RESERVED_1
};

enum p1_fault {
 P1_F_OWNER=1, P1_F_QUEUE=2, P1_F_PACKET=4, P1_F_LATE=8,
 P1_F_LIMIT=16, P1_F_GUARD=32, P1_F_RESET=64, P1_F_ACCOUNT=128
};

enum p1_request { P1_REQ_STALL, P1_REQ_ACK, P1_REQ_CLASS };
enum { P1_CTRL_AVAIL=0x0400, P1_CTRL_FULL=0x8000, P1_CTRL_LEN=0x03ff };

bool p1_platform_init(mm_pcm1 *);
void p1_platform_task(mm_pcm1 *);
uint64_t p1_platform_us(mm_pcm1 *);
uint32_t p1_platform_lock(void);
void p1_platform_unlock(uint32_t);
struct p1_hw p1_platform_hw(mm_pcm1 *);

bool p1_preload(mm_pcm1 *, uint8_t packet[P1_PACKET]);
void p1_note_fault(mm_pcm1 *, enum p1_fault);
bool p1_submit_allowed(mm_pcm1 *, uint16_t len, uint16_t mps, bool active);
void p1_arm(mm_pcm1 *, uint32_t ctrl, uint8_t ep_flags, uint16_t first);
uint32_t p1_irq(mm_pcm1 *, struct p1_hw);
void p1_queue_result(mm_pcm1 *, bool enqueued, bool success, uint32_t len, uint32_t ticket);
bool p1_consume_begin(mm_pcm1 *, bool success, uint32_t len, uint32_t ticket);
void p1_consume_end(mm_pcm1 *);
void p1_reset(mm_pcm1 *);
void p1_mount(mm_pcm1 *, bool mounted);
enum p1_request p1_set_begin(mm_pcm1 *, uint8_t bm, uint16_t value,
                             uint16_t index, uint16_t length);
void p1_set_done(mm_pcm1 *, bool ok);
bool p1_pristine_locked(mm_pcm1 *);
void p1_refuse_locked(mm_pcm1 *);
bool p1_snapshot(mm_pcm1 *, uint8_t bm, uint8_t req, uint16_t tag,
                 uint16_t index, uint16_t length);
size_t p1_clock_read(uint8_t bm, uint8_t req, uint16_t value, uint16_t index,
                     uint16_t length, uint8_t out[14]);
extern const uint8_t p1_device_descriptor[18], p1_config_descriptor[127];

#endif
