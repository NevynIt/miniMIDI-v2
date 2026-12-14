#include "ep0obs_trace.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum defect {
    GOOD, OLD_IN, OLD_OUT, OLD_COMPLETION, OLD_RESET, CO_SETUP_RESET,
    SETUP_QUEUE_FAIL, WRONG_SETUP_TAG, DRAINED_NO_RESET, SKIP_SETUP,
    DIRTY_STAGE, NOT_CONFIGURED, BAD_TRIGGER, WRONGLEN_TRIGGER,
    EARLY_ACK, DIRECT_ZLP, DATA_ZLP, BAD_PUBLISH, SETUP_AT_PUBLISH,
    RESET_AFTER_PUBLISH, SUBMIT_FAIL, NO_PUBLISH, OLD_OUT_IRQ, WRONG_BANK_AT_IRQ,
    CO_SETUP_AT_IRQ, CO_RESET_AT_IRQ, REPLACED_SETUP, RESET_BEFORE_IRQ,
    NO_IRQ, FAILED_ENQUEUE, WRONG_RESULT, WRONG_COMPLETION_TAG, DUPLICATE,
    NO_QUEUE_TERMINAL, LOST_CONSUME, IRQ_AFTER_EXPIRY, REVERSED_CLOCK,
    PRESENTED_WRONG_CONTEXT, NO_CONTEXT, CALLBACK_FAIL, PENDING_AT_FINISH,
    CONFIG_CHANGED, SETUP_DURING_CALLBACK, RESET_DURING_CALLBACK, EXPIRED_END,
    STALE_DIRTY_HISTORY, DEFECT_COUNT
};

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "case=%d line=%d: %s\n", \
    (int)v, __LINE__, #expr); exit(1); } } while (0)

static const uint8_t exact[8] = {0x40,0x5e,0x4f,0x53,0x00,0x02,0,0};

static void one(enum defect v)
{
    struct ep0obs s = {0};
    uint8_t setup[8];
    memcpy(setup, exact, sizeof setup);
    if (v == BAD_TRIGGER) setup[1] ^= 1;
    if (v == WRONGLEN_TRIGGER) setup[6] = 1;
    if (v != DRAINED_NO_RESET) {
        ep0obs_edge(&s, false, true, false);
        ep0obs_enqueued(&s, E0_EV_RESET, true, 0, false);
        if (v != OLD_RESET) CHECK(!ep0obs_dequeued(&s, E0_EV_RESET, 0, false));
    }
    if (v == OLD_COMPLETION) ep0obs_enqueued(&s, E0_EV_TRANSFER, true, 0, true);
    if (v == STALE_DIRTY_HISTORY) ep0obs_edge(&s, true, false, true);
    ep0obs_edge(&s, true, v == CO_SETUP_RESET, v == OLD_IN || v == OLD_OUT);
    uint32_t tag = ep0obs_capture(&s, setup, 100);
    if (v == BAD_TRIGGER || v == WRONGLEN_TRIGGER) {
        CHECK(tag == 0 && s.phase == E0_IDLE);
        CHECK(!ep0obs_begin(&s, setup, true, 101));
        return;
    }
    if (v == OLD_IN || v == OLD_OUT || v == OLD_COMPLETION || v == OLD_RESET ||
        v == CO_SETUP_RESET || v == DRAINED_NO_RESET || v == STALE_DIRTY_HISTORY) {
        CHECK(!tag && s.phase == E0_FAILED && s.fault == E0_DIRTY);
        return;
    }
    CHECK(tag && s.phase == E0_SETUP);
    ep0obs_enqueued(&s, E0_EV_SETUP, v != SETUP_QUEUE_FAIL,
                     v == WRONG_SETUP_TAG ? tag + 1 : tag, true);
    if (v == SETUP_QUEUE_FAIL || v == WRONG_SETUP_TAG) {
        CHECK(s.phase == E0_FAILED && s.fault == E0_QUEUE);
        return;
    }
    CHECK(s.phase == E0_SETUP_QUEUED);
    CHECK(ep0obs_dequeued(&s, E0_EV_SETUP, tag, true));
    if (v == SKIP_SETUP) {
        ep0obs_break(&s, E0_ORDER);
        CHECK(s.phase == E0_FAILED);
        return;
    }
    ep0obs_stage(&s, tag, v != DIRTY_STAGE, v == NOT_CONFIGURED ? 0u : 1u, 101);
    if (v == DIRTY_STAGE || v == NOT_CONFIGURED) {
        CHECK(s.phase == E0_FAILED && s.fault == E0_DIRTY);
        return;
    }
    CHECK(s.phase == E0_STAGE);
    if (v == EARLY_ACK) {
        ep0obs_context(&s, exact);
        CHECK(s.phase == E0_FAILED && s.fault == E0_ORDER);
        return;
    }
    if (v == DIRECT_ZLP || v == DATA_ZLP) {
        ep0obs_publish(&s, true, false);
        CHECK(s.phase == E0_FAILED && s.fault == E0_SHAPE);
        return;
    }
    CHECK(ep0obs_begin(&s, exact, true, 102));
    if (v != NO_PUBLISH) ep0obs_publish(&s, v != BAD_PUBLISH, v == SETUP_AT_PUBLISH);
    ep0obs_submitted(&s, v != SUBMIT_FAIL, v == RESET_AFTER_PUBLISH);
    if (v >= BAD_PUBLISH && v <= NO_PUBLISH) {
        CHECK(s.phase == E0_FAILED);
        return;
    }
    CHECK(s.phase == E0_ARMED);
    if (v == REPLACED_SETUP || v == RESET_BEFORE_IRQ) {
        ep0obs_edge(&s, v == REPLACED_SETUP, v == RESET_BEFORE_IRQ, false);
        CHECK(s.phase == E0_FAILED && s.fault == E0_CROSSING);
        return;
    }
    if (v == NO_IRQ) {
        ep0obs_tick(&s, 100 + E0_DEADLINE_US - 1);
        CHECK(s.phase == E0_ARMED);
        ep0obs_tick(&s, 100 + E0_DEADLINE_US);
        CHECK(s.phase == E0_FAILED && s.fault == E0_TIMEOUT);
        return;
    }
    const uint64_t irq_time = v == IRQ_AFTER_EXPIRY ? 100 + E0_DEADLINE_US :
                              v == REVERSED_CLOCK ? 99 : 103;
    const uint32_t completion = ep0obs_irq(&s, v != OLD_OUT_IRQ && v != WRONG_BANK_AT_IRQ,
                                           v == CO_SETUP_AT_IRQ || v == CO_RESET_AT_IRQ, irq_time);
    if ((v >= OLD_OUT_IRQ && v <= CO_RESET_AT_IRQ) ||
        v == IRQ_AFTER_EXPIRY || v == REVERSED_CLOCK) {
        CHECK(!completion && s.phase == E0_FAILED);
        return;
    }
    CHECK(completion == tag && s.phase == E0_IRQ);
    if (v == NO_QUEUE_TERMINAL) {
        ep0obs_tick(&s, 100 + E0_DEADLINE_US);
        CHECK(s.phase == E0_FAILED && s.fault == E0_TIMEOUT);
        return;
    }
    ep0obs_enqueued(&s, E0_EV_TRANSFER, v != FAILED_ENQUEUE,
                     v == WRONG_COMPLETION_TAG ? completion + 1 : completion, v != WRONG_RESULT);
    if (v >= FAILED_ENQUEUE && v <= WRONG_COMPLETION_TAG) {
        CHECK(s.phase == E0_FAILED && s.fault == E0_QUEUE);
        return;
    }
    CHECK(s.phase == E0_QUEUED);
    if (v == DUPLICATE) {
        ep0obs_enqueued(&s, E0_EV_TRANSFER, true, completion, true);
        CHECK(s.phase == E0_FAILED && s.fault == E0_QUEUE);
        return;
    }
    if (v == LOST_CONSUME) {
        ep0obs_tick(&s, 100 + E0_DEADLINE_US);
        CHECK(s.phase == E0_FAILED && s.fault == E0_TIMEOUT);
        return;
    }
    CHECK(ep0obs_dequeued(&s, E0_EV_TRANSFER, completion, true));
    if (v == SETUP_DURING_CALLBACK || v == RESET_DURING_CALLBACK)
        ep0obs_edge(&s, v == SETUP_DURING_CALLBACK, v == RESET_DURING_CALLBACK, false);
    if (v != NO_CONTEXT) {
        if (v == PRESENTED_WRONG_CONTEXT) setup[0] = 0xc0;
        ep0obs_context(&s, setup);
    }
    if (v == GOOD) CHECK(s.phase == E0_CONSUME && s.matched_context);
    ep0obs_finish(&s, v != CALLBACK_FAIL, v != PENDING_AT_FINISH,
                  v == CONFIG_CHANGED ? 2u : 1u, v == EXPIRED_END ? 100 + E0_DEADLINE_US : 104);
    CHECK(s.phase == (v == GOOD ? E0_OBSERVED : E0_FAILED));
    if (v == GOOD) {
        CHECK(s.tag == s.setup_seq && s.epoch == 1 && s.pending == 0 && s.fault == E0_NONE);
        /* A future reset cannot turn this historical record into a new ticket. */
        ep0obs_edge(&s, false, true, false);
        ep0obs_edge(&s, true, false, false);
        CHECK(ep0obs_capture(&s, exact, 106) == 0 && s.phase == E0_OBSERVED);
    }
}

int main(void)
{
    for (enum defect v = GOOD; v < DEFECT_COUNT; ++v) one(v);
    printf("PASS: %u EP0 observer traces, one historical observation, no activation\n",
           (unsigned)DEFECT_COUNT);
    return 0;
}
