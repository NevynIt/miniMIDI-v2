#include "ep0obs_trace.h"

#include <string.h>

bool ep0obs_exact(const void *setup)
{
    static const uint8_t exact[8] = {
        E0_REQ_TYPE, E0_REQ, E0_VALUE & 255, E0_VALUE >> 8, E0_INDEX & 255, E0_INDEX >> 8, 0, 0
    };
    return setup && memcmp(setup, exact, sizeof exact) == 0;
}

static bool tracking(const struct ep0obs *s)
{
    return s->phase > E0_IDLE && s->phase < E0_OBSERVED;
}

void ep0obs_break(struct ep0obs *s, enum ep0obs_fault f)
{
    if (tracking(s)) {
        s->phase = E0_FAILED;
        s->fault = f;
    }
}

void ep0obs_edge(struct ep0obs *s, bool setup, bool reset, bool dirty)
{
    if (dirty || (setup && reset) || ((setup || reset) && s->pending != 0))
        s->unsafe_history = true;
    if (setup || reset) ep0obs_break(s, E0_CROSSING);
    if (setup && ++s->setup_seq == 0) s->unsafe_history = true;
    if (reset && ++s->epoch == 0) s->unsafe_history = true;
}

uint32_t ep0obs_capture(struct ep0obs *s, const void *setup, uint64_t now)
{
    if (s->phase != E0_IDLE || !ep0obs_exact(setup)) return 0;
    s->phase = E0_SETUP;
    s->started = now;
    s->last = now;
    s->tag = s->setup_seq;
    if (!s->tag || !s->epoch || s->pending || s->unsafe_history) {
        ep0obs_break(s, E0_DIRTY);
        return 0;
    }
    return s->tag;
}

void ep0obs_enqueued(struct ep0obs *s, enum ep0obs_event kind,
                     bool ok, uint32_t tag, bool shape)
{
    if (!ok || s->pending == UINT32_MAX) {
        s->unsafe_history = true;
        ep0obs_break(s, E0_QUEUE);
        return;
    }
    ++s->pending;
    if (!tracking(s)) return;
    if (s->pending != 1 || !shape || !tag || tag != s->tag) {
        ep0obs_break(s, E0_QUEUE);
        return;
    }
    if (kind == E0_EV_SETUP && s->phase == E0_SETUP) s->phase = E0_SETUP_QUEUED;
    else if (kind == E0_EV_TRANSFER && s->phase == E0_IRQ) s->phase = E0_QUEUED;
    else ep0obs_break(s, E0_ORDER);
}

bool ep0obs_dequeued(struct ep0obs *s, enum ep0obs_event kind,
                     uint32_t tag, bool shape)
{
    if (!s->pending) {
        s->unsafe_history = true;
        ep0obs_break(s, E0_QUEUE);
        return false;
    }
    --s->pending;
    if (!tracking(s)) return false;
    if (s->pending || !shape || !tag || tag != s->tag) {
        ep0obs_break(s, E0_QUEUE);
        return false;
    }
    if (kind == E0_EV_SETUP && s->phase == E0_SETUP_QUEUED) return true;
    if (kind == E0_EV_TRANSFER && s->phase == E0_QUEUED) {
        s->phase = E0_CONSUME;
        return true;
    }
    ep0obs_break(s, E0_ORDER);
    return false;
}

void ep0obs_tick(struct ep0obs *s, uint64_t now)
{
    if (!tracking(s)) return;
    if (now < s->last || now - s->started >= E0_DEADLINE_US) ep0obs_break(s, E0_TIMEOUT);
    else s->last = now;
}

void ep0obs_stage(struct ep0obs *s, uint32_t tag, bool clean, uint32_t configuration, uint64_t now)
{
    ep0obs_tick(s, now);
    if (!tracking(s)) return;
    if (s->phase != E0_SETUP_QUEUED || !tag || s->tag != tag || s->setup_seq != tag || s->pending) {
        ep0obs_break(s, E0_ORDER);
    } else if (!clean || !configuration || s->unsafe_history) {
        ep0obs_break(s, E0_DIRTY);
    } else {
        s->configuration = configuration;
        s->phase = E0_STAGE;
    }
}

bool ep0obs_begin(struct ep0obs *s, const void *setup, bool clean, uint64_t now)
{
    ep0obs_tick(s, now);
    if (!tracking(s)) return false;
    if (s->phase != E0_STAGE || !ep0obs_exact(setup) || !clean || s->pending) {
        ep0obs_break(s, E0_CROSSING);
        return false;
    }
    s->phase = E0_SUBMIT;
    return true;
}

void ep0obs_publish(struct ep0obs *s, bool valid_bank, bool crossing)
{
    if (!tracking(s)) return;
    if (crossing) ep0obs_break(s, E0_CROSSING);
    else if (s->phase != E0_SUBMIT || !valid_bank) ep0obs_break(s, E0_SHAPE);
    else s->phase = E0_PUBLISHED;
}

void ep0obs_submitted(struct ep0obs *s, bool stack_ok, bool crossing)
{
    if (!tracking(s)) return;
    if (crossing) ep0obs_break(s, E0_CROSSING);
    else if (!stack_ok || s->phase != E0_PUBLISHED) ep0obs_break(s, E0_STACK);
    else s->phase = E0_ARMED;
}

uint32_t ep0obs_irq(struct ep0obs *s, bool valid_terminal, bool crossing, uint64_t now)
{
    ep0obs_tick(s, now);
    if (!tracking(s)) return 0;
    if (crossing) ep0obs_break(s, E0_CROSSING);
    else if (s->phase != E0_ARMED || !valid_terminal || s->pending) ep0obs_break(s, E0_SHAPE);
    else {
        s->phase = E0_IRQ;
        return s->tag;
    }
    return 0;
}

void ep0obs_context(struct ep0obs *s, const void *setup)
{
    if (!tracking(s)) return;
    if (s->phase != E0_CONSUME || s->matched_context || !ep0obs_exact(setup))
        ep0obs_break(s, E0_ORDER);
    else s->matched_context = true;
}

void ep0obs_finish(struct ep0obs *s, bool stack_ok, bool clean, uint32_t configuration, uint64_t now)
{
    ep0obs_tick(s, now);
    if (!tracking(s)) return;
    if (!clean || s->pending || configuration != s->configuration) ep0obs_break(s, E0_CROSSING);
    else if (!stack_ok || s->phase != E0_CONSUME || !s->matched_context)
        ep0obs_break(s, E0_STACK);
    else s->phase = E0_OBSERVED;
}
