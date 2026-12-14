#include "ep0.h"

uint16_t ep0obs_key(const void *setup)
{
    if (!setup) return 0;
    const uint8_t *p = setup;
    if (p[0] != E0_REQ_TYPE || p[1] != E0_REQ || p[4] != (E0_INDEX & 255) ||
        p[5] != (E0_INDEX >> 8) || p[6] || p[7]) return 0;
    return (uint16_t)((uint16_t)p[2] | ((uint16_t)p[3] << 8));
}

bool ep0obs_exact(const void *setup) { return ep0obs_key(setup) != 0; }

bool ep0obs_matches(const struct ep0obs *s, const void *setup)
{
    return s->key && ep0obs_key(setup) == s->key;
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
    const uint16_t key = ep0obs_key(setup);
    if (s->phase != E0_IDLE || !key) return 0;
    s->key = key;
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
    if (s->phase != E0_STAGE || !ep0obs_matches(s, setup) || !clean || s->pending) {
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
    if (s->phase != E0_CONSUME || s->matched_context || !ep0obs_matches(s, setup))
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
