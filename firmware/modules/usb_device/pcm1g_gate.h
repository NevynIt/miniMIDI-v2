#ifndef PCM1G_GATE_H
#define PCM1G_GATE_H

#include "pcm1.h"
#include "ep0.h"

enum g_state { G_CLOSED, G_TRACKING, G_ELIGIBLE, G_SPENT, G_FAILED };
enum g_failure { G_NONE, G_FORMAT_OR_REPLAY, G_EP0_UNATTRIBUTED, G_NEXT_SETUP,
                 G_EXPIRY_OR_CLOCK, G_CONFIG_OR_RESET, G_PCM_OR_CLASS, G_LIMIT };
enum { G_BYTES = 128, G_DEADLINE_US = 250000 };
enum g_word {
    G_MAGIC, G_TAG, G_COOKIE_LO, G_COOKIE_HI, G_NOW_LO, G_NOW_HI, G_SETUP_SEQ,
    G_RESET_EPOCH, G_P1_RESET, G_P1_MOUNT, G_CONFIG, G_STATE, G_FAILURE, G_DENIED,
    G_K, G_GRANT_SEQ, G_TERMINAL_TICKET, G_CONSUME_SEQ, G_GRANT_ORD, G_CONSUME_ORD,
    G_SETUP_US, G_SETUP_US_HI, G_TERMINAL_US, G_TERMINAL_US_HI, G_CONSUME_US,
    G_CONSUME_US_HI, G_ARMS_TERMINAL, G_ARMS_CONSUME, G_START_ORD, G_FIRST_TICKET,
    G_FLAGS, G_UNSAFE
};
enum {
    G_M_STAGE=1u, G_M_BANK=2u, G_M_HW=4u, G_M_QUEUE=8u, G_M_CONSUME=16u, G_M_CLEAN=32u
};

struct p1g_gate {
    struct ep0obs ep;
    uint64_t cookie, setup_us, terminal_us, consume_us, last_us;
    uint32_t gate, failure, denied, flags, key, grant_seq, terminal, consume_seq;
    uint32_t reset, mount, epoch, cfg, arms_terminal, arms_consume, start_ord, first_ticket;
    uint32_t next_seq, dispatch_seq, decisions, grant_ord, consume_ord;
    bool next_enqueued, next_popped, priming, dirty_setup, used_reply, blocked_reply;
    uint8_t reply[G_BYTES];
};

/* Raw eight-byte setups with explicit endian. Every mutator below is serialized
   by the sole pump or its short IRQ fence (or the sole RP2040 DCD IRQ). */
bool p1g_reserved(const void *setup);
bool p1g_next(const void *setup);
bool p1g_read_shape(const void *setup);
void p1g_fail(mm_pcm1 *, enum g_failure);
void p1g_lifecycle(mm_pcm1 *);
void p1g_tick(mm_pcm1 *, uint64_t);
void p1g_edge(mm_pcm1 *, bool setup, bool reset, bool dirty, bool ambiguous, uint64_t);
uint32_t p1g_capture(mm_pcm1 *, const void *setup, bool coherent, uint64_t);
void p1g_queue(mm_pcm1 *, enum ep0obs_event, bool, uint32_t, const void *setup, bool result_shape);
bool p1g_pop(mm_pcm1 *, enum ep0obs_event, uint32_t, const void *setup, bool result_shape);
void p1g_skip(mm_pcm1 *, uint32_t tag);
void p1g_dispatch(mm_pcm1 *, uint32_t tag, const void *setup, bool ep_idle, uint8_t cfg, uint64_t now);
void p1g_dispatch_end(mm_pcm1 *, bool handled);
void p1g_status_begin(mm_pcm1 *, const void *setup, bool ep_idle, uint64_t now);
void p1g_status_bank(mm_pcm1 *, bool valid, bool crossing);
void p1g_status_submitted(mm_pcm1 *, bool ok, bool crossing);
uint32_t p1g_status_irq(mm_pcm1 *, bool valid, bool crossing, uint64_t now);
bool p1g_status_done(mm_pcm1 *, uint32_t tag, bool success, bool crossing);
void p1g_status_context(mm_pcm1 *, const void *setup, bool good);
void p1g_status_finish(mm_pcm1 *, bool ok, bool ep_idle, uint8_t cfg, uint64_t now);
bool p1g_spend(mm_pcm1 *, const void *setup, bool ep_idle, uint8_t cfg, uint64_t now);
bool p1g_prime(mm_pcm1 *, bool crossing, uint64_t now);
void p1g_class_result(mm_pcm1 *, bool ok);
bool p1g_snapshot(mm_pcm1 *, const void *setup, bool ep_idle, uint8_t cfg, uint64_t now);

#endif
