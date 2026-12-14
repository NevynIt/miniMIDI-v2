#include "core.h"

#include <string.h>

_Static_assert(P1_W_RESERVED_1 == 63, "P1 wire slot count");
enum { P1_STOP_DEADLINE_US = 250000 };

static bool inc(mm_pcm1 *d, uint32_t *p)
{
    if (*p == UINT32_MAX) {
        d->words[P1_W_FAULT] |= P1_F_LIMIT;
        return false;
    }
    ++*p;
    return true;
}

static uint32_t order(mm_pcm1 *d)
{
    return inc(d, &d->words[P1_W_ORD]) ? d->words[P1_W_ORD] : 0;
}

static uint32_t refs(const mm_pcm1 *d)
{
    return (uint32_t)d->q_count + (d->dispatch.ticket ? 1u : 0u);
}

static uint32_t owned(struct p1_hw hw)
{
    return ((hw.ctrl & P1_CTRL_AVAIL) ? 1u : 0u) |
           (((hw.ctrl >> 16) & P1_CTRL_AVAIL) ? 2u : 0u);
}

static bool good_arm(struct p1_hw hw, const struct p1_owner *a)
{
    return hw.stable && hw.iso && hw.flags == 1 && !hw.pending &&
           owned(hw) == 1 && (hw.ctrl & (P1_CTRL_FULL | P1_CTRL_LEN)) ==
           (P1_CTRL_FULL | P1_PACKET) && a->ticket && a->len == P1_PACKET;
}

static void record_bank(uint32_t *to, struct p1_hw hw, const struct p1_owner *a)
{
    memset(to, 0, 8 * sizeof(*to));
    if (!good_arm(hw, a)) return;
    to[0] = a->ticket;
    to[1] = a->epoch;
    to[2] = a->packet;
    to[3] = 0;
    to[4] = a->len;
    to[5] = hw.ctrl & UINT32_C(0xffff);
    to[6] = hw.flags;
    to[7] = hw.pending ? 1u : 0u;
}

static void ambiguous(mm_pcm1 *d, enum p1_fault why)
{
    d->words[P1_W_FAULT] |= (uint32_t)why;
    (void)inc(d, &d->words[P1_W_AMBIG]);
}

static void late(mm_pcm1 *d)
{
    d->words[P1_W_FAULT] |= P1_F_LATE;
    (void)inc(d, &d->words[P1_W_LATE]);
}

void p1_note_fault(mm_pcm1 *d, enum p1_fault why)
{
    const uint32_t key = p1_platform_lock();
    d->words[P1_W_FAULT] |= (uint32_t)why;
    p1_platform_unlock(key);
}

bool mm_pcm1_init(mm_pcm1 *d)
{
    if (!d) return false;
    memset(d, 0, sizeof(*d));
    d->words[P1_W_MAGIC] = UINT32_C(0x31533150);
    d->withdrawal.magic = UINT32_C(0x31574450); /* PDW1, retained RAM only */
    d->withdrawal.version = 1;
    d->ready = p1_platform_init(d);
    return d->ready;
}

static bool active_ok(const mm_pcm1 *d)
{
    return d->words[P1_W_ALT] == 1 && d->words[P1_W_EPOCH] &&
           d->words[P1_W_CONFIG] == 1 && !d->words[P1_W_FAULT] &&
           d->withdrawal.phase != WD_BLOCKED && p1_platform_clock_ok(d);
}

bool p1_preload(mm_pcm1 *d, uint8_t packet[P1_PACKET])
{
    const uint32_t key = p1_platform_lock();
    if (!active_ok(d) || d->prepared || d->live.ticket || d->irq.ticket ||
        d->q_count || d->words[P1_W_N_ARM] == UINT32_MAX) {
        d->words[P1_W_FAULT] |= P1_F_PACKET;
        p1_platform_unlock(key);
        return false;
    }
    const uint32_t e = d->words[P1_W_EPOCH], p = d->words[P1_W_N_ARM];
    const uint16_t band = (uint16_t)(((e & 1u) << 15) | ((e >> 1u) << 12));
    d->prepared_first = (uint16_t)(band | ((48u * p) & 0xfffu));
    d->prepared = true;
    p1_platform_unlock(key);
    for (unsigned i = 0; i < P1_SAMPLES; ++i) {
        const uint16_t sample = (uint16_t)(band | ((48u * p + i) & 0xfffu));
        packet[2*i] = (uint8_t)sample;
        packet[2*i+1] = (uint8_t)(sample >> 8);
    }
    return true;
}

/* Called with native IRQ excluded from preflight through hardware publication.
   The active class callback may still hold the previous, already dequeued ref. */
bool p1_submit_allowed(mm_pcm1 *d, uint16_t len, uint16_t mps, bool active)
{
    const struct p1_hw hw = p1_platform_hw(d);
    if (!active_ok(d) || !d->prepared || len != P1_PACKET || mps != P1_PACKET ||
        active || d->live.ticket || d->irq.ticket || d->q_count ||
        !hw.stable || !hw.iso || hw.flags != 1 || hw.pending || owned(hw)) {
        d->words[P1_W_FAULT] |= P1_F_PACKET;
        return false;
    }
    if (d->next_ticket == UINT32_MAX || d->words[P1_W_ORD] == UINT32_MAX ||
        d->words[P1_W_N_ARM] == UINT32_MAX || d->words[P1_W_PRELOAD] == UINT32_MAX) {
        d->words[P1_W_FAULT] |= P1_F_LIMIT;
        return false;
    }
    return true;
}

void p1_arm(mm_pcm1 *d, uint32_t ctrl, uint8_t flags, uint16_t first)
{
    if (!active_ok(d) || !d->prepared || d->live.ticket || flags != 1 ||
        (ctrl & (P1_CTRL_AVAIL | P1_CTRL_FULL | P1_CTRL_LEN)) !=
        (P1_CTRL_AVAIL | P1_CTRL_FULL | P1_PACKET) ||
        ((ctrl >> 16) & P1_CTRL_AVAIL) || first != d->prepared_first) {
        ambiguous(d, P1_F_PACKET);
        return;
    }
    const uint32_t p = d->words[P1_W_N_ARM], stamp = order(d);
    if (!stamp || !inc(d, &d->next_ticket) || !inc(d, &d->words[P1_W_N_ARM]) ||
        !inc(d, &d->words[P1_W_PRELOAD])) return;
    d->live = (struct p1_owner){d->next_ticket, d->words[P1_W_EPOCH], p, 0, P1_PACKET};
    d->prepared = false;
    if (p == 0) {
        d->words[P1_W_FIRST_ARM_ORD] = stamp;
        d->words[P1_W_FIRST_TICKET] = d->live.ticket;
        d->words[P1_W_FIRST_EPOCH] = d->live.epoch;
        d->words[P1_W_FIRST_P] = p;
        d->words[P1_W_FIRST_LEN] = P1_PACKET;
        d->words[P1_W_FIRST_BITS] = first;
    }
}

uint32_t p1_irq(mm_pcm1 *d, struct p1_hw hw)
{
    if (d->words[P1_W_ALT] == 0 && d->words[P1_W_FENCE_ORD]) late(d);
    if (d->irq.ticket || !d->live.ticket || !hw.stable || !hw.iso || hw.flags != 1 ||
        !hw.pending || owned(hw) || (hw.ctrl & (P1_CTRL_FULL | P1_CTRL_LEN)) != P1_PACKET) {
        ambiguous(d, P1_F_OWNER);
        return 0;
    }
    d->irq = d->live;
    d->irq.irq_order = order(d);
    return d->irq.irq_order ? d->irq.ticket : 0;
}

void p1_queue_result(mm_pcm1 *d, bool enqueued, bool success, uint32_t len, uint32_t ticket_tag)
{
    if (!enqueued) {
        ambiguous(d, P1_F_QUEUE);
        return;
    }
    if (!success || len != P1_PACKET || !d->irq.ticket || !d->irq.irq_order ||
        d->irq.ticket != d->live.ticket || d->irq.ticket != ticket_tag) {
        ambiguous(d, P1_F_OWNER);
        return;
    }
    if (d->q_count == 4) {
        ambiguous(d, P1_F_QUEUE);
        return;
    }
    if (!inc(d, &d->words[P1_W_N_HW])) return;
    const struct p1_owner ticket = d->irq;
    d->pending[(d->q_read + d->q_count) & 3u] = ticket;
    ++d->q_count;
    d->irq = d->live = (struct p1_owner){0};
    d->words[P1_W_LAST_IRQ] = ticket.ticket;
    if (!ticket.packet) {
        d->words[P1_W_FIRST_IRQ] = ticket.ticket;
        d->words[P1_W_FIRST_IRQ_ORD] = ticket.irq_order;
    }
}

bool p1_consume_begin(mm_pcm1 *d, bool success, uint32_t len, uint32_t ticket_tag)
{
    const uint32_t key = p1_platform_lock();
    bool run_audio = false;
    if (d->dispatch.ticket || !d->q_count) {
        ambiguous(d, P1_F_OWNER);
    } else {
        const struct p1_owner tag = d->pending[d->q_read];
        if (!success || len != tag.len || !tag.ticket || tag.ticket != ticket_tag || tag.epoch != d->words[P1_W_EPOCH]) {
            ambiguous(d, P1_F_OWNER);
        } else {
            d->q_read = (uint8_t)((d->q_read + 1u) & 3u);
            --d->q_count;
            d->dispatch = tag;
            run_audio = active_ok(d);
        }
    }
    p1_platform_unlock(key);
    return run_audio;
}

void p1_consume_end(mm_pcm1 *d)
{
    const uint32_t key = p1_platform_lock();
    if (d->dispatch.ticket) {
        const struct p1_owner tag = d->dispatch;
        d->dispatch = (struct p1_owner){0};
        const uint32_t stamp = order(d);
        if (stamp && inc(d, &d->words[P1_W_N_SW])) {
            d->words[P1_W_LAST_SW] = tag.ticket;
            if (!tag.packet) {
                d->words[P1_W_FIRST_SW] = tag.ticket;
                d->words[P1_W_FIRST_SW_ORD] = stamp;
            }
        }
    }
    p1_platform_unlock(key);
}

void p1_reset(mm_pcm1 *d)
{
    const uint32_t key = p1_platform_lock();
    (void)inc(d, &d->words[P1_W_RESET]);
    d->words[P1_W_CONFIG] = 0;
    if (d->words[P1_W_EPOCH]) d->words[P1_W_FAULT] |= P1_F_RESET;
    p1_platform_unlock(key);
}

void p1_mount(mm_pcm1 *d, bool mounted)
{
    const uint32_t key = p1_platform_lock();
    if (mounted) (void)inc(d, &d->words[P1_W_MOUNT]);
    if (d->words[P1_W_EPOCH]) d->words[P1_W_FAULT] |= P1_F_RESET;
    d->words[P1_W_CONFIG] = mounted ? 1u : 0u;
    p1_platform_unlock(key);
}

static uint32_t unresolved(const mm_pcm1 *d)
{
    return refs(d) + (d->irq.ticket ? 1u : 0u);
}

static bool finished_counts(const mm_pcm1 *d)
{
    const uint32_t *w = d->words;
    return w[P1_W_N_ARM] == w[P1_W_PRELOAD] && w[P1_W_N_ARM] >= w[P1_W_N_HW] &&
           w[P1_W_N_ARM] - w[P1_W_N_HW] == w[P1_W_N_CANCEL] &&
           w[P1_W_N_HW] == w[P1_W_N_SW];
}

static bool clean(const mm_pcm1 *d, struct p1_hw hw)
{
    return hw.stable && !(hw.flags & 2u) && !owned(hw) && !hw.pending &&
           !d->live.ticket && !d->prepared && !unresolved(d) && finished_counts(d);
}

static void start_locked(mm_pcm1 *d)
{
    uint32_t *const w = d->words;
    w[P1_W_START_ORD] = order(d);
    ++w[P1_W_EPOCH];
    w[P1_W_ALT] = 1;
    w[P1_W_N_ARM] = w[P1_W_N_HW] = w[P1_W_N_SW] = w[P1_W_PRELOAD] = w[P1_W_N_CANCEL] = 0;
    memset(&w[P1_W_FIRST_ARM_ORD], 0,
        (P1_W_FIRST_SW_ORD - P1_W_FIRST_ARM_ORD + 1u) * sizeof(*w));
}

static void stop_locked(mm_pcm1 *d, struct p1_hw hw)
{
    uint32_t *const w = d->words;
    w[P1_W_STOP_EPOCH] = w[P1_W_EPOCH];
    w[P1_W_STOP] = P1_PENDING;
    w[P1_W_STOP_ORD] = order(d);
    w[P1_W_STOP_OWN] = owned(hw);
    w[P1_W_STOP_REFS] = unresolved(d);
    record_bank(&w[P1_W_ENTRY], hw, &d->live);
    memset(&w[P1_W_FENCE_ORD], 0, (P1_W_CANCEL_ACK - P1_W_FENCE_ORD + 1u) * sizeof(*w));
    d->quiet_at_stop = clean(d, hw);
    d->stop_us = p1_platform_us(d);
    w[P1_W_ALT] = 0; /* gate the generator before the class tears down */
}

enum p1_request p1_set_begin(mm_pcm1 *d, uint8_t bm, uint16_t value,
                             uint16_t index, uint16_t length)
{
    if (bm != 0x01 || index != P1_AS_IF || length || value > 1)
        return P1_REQ_STALL;
    const uint32_t key = p1_platform_lock();
    uint32_t *const w = d->words;
    enum p1_request result = P1_REQ_STALL;
    if (w[P1_W_CONFIG] != 1 || d->pending_alt) {
        w[P1_W_FAULT] |= P1_F_GUARD;
    } else if (value == 0) {
        if (w[P1_W_ALT] == 0) result = P1_REQ_ACK;
        else {
            stop_locked(d, p1_platform_hw(d));
            result = P1_REQ_CLASS;
        }
    } else if (d->withdrawal.phase == WD_BLOCKED || !p1_platform_clock_ok(d) ||
               w[P1_W_ALT] || w[P1_W_FAULT] || w[P1_W_STOP] == P1_RETIRE_BLOCKED ||
               w[P1_W_STOP] == P1_PENDING || !clean(d, p1_platform_hw(d))) {
        (void)inc(d, &w[P1_W_REFUSE]);
    } else if (w[P1_W_EPOCH] >= 15 || w[P1_W_ORD] >= UINT32_MAX - 1u ||
               d->next_ticket == UINT32_MAX) {
        w[P1_W_FAULT] |= P1_F_LIMIT;
        (void)inc(d, &w[P1_W_REFUSE]);
    } else {
        start_locked(d);
        result = P1_REQ_CLASS;
    }
    if (result == P1_REQ_CLASS) {
        d->pending_alt = true;
        d->next_alt = (uint8_t)value;
    }
    p1_platform_unlock(key);
    return result;
}

static void evaluate_stop(mm_pcm1 *d);

bool p1_withdraw_owner(const mm_pcm1 *d, struct wd_owner old)
{
    const uint32_t *w = d->words;
    return d->pending_alt && d->next_alt == 0 && !w[P1_W_ALT] &&
           w[P1_W_STOP] == P1_PENDING && !w[P1_W_FAULT] && w[P1_W_CONFIG] == 1 &&
           w[P1_W_EPOCH] == old.epoch && w[P1_W_RESET] == old.reset && w[P1_W_MOUNT] == old.mount &&
           old.setup && old.setup == d->stop_setup_seq && old.setup == d->setup_seq &&
           old.ticket && old.ticket == w[P1_W_FIRST_TICKET] &&
           old.ticket == d->live.ticket && old.epoch == d->live.epoch && !old.packet &&
           !d->live.packet && d->live.len == P1_PACKET && !d->live.irq_order &&
           !d->prepared && !d->irq.ticket && !refs(d) &&
           w[P1_W_N_ARM] == 1 && w[P1_W_PRELOAD] == 1 &&
           !w[P1_W_N_HW] && !w[P1_W_N_SW] && !w[P1_W_N_CANCEL];
}

bool p1_commit_withdraw(mm_pcm1 *d)
{
    struct wd_record *r = &d->withdrawal;
    if (r->phase != WD_RELEASED || r->verified_withdrawals != 1 ||
        !p1_withdraw_owner(d, r->old)) return false;
    uint32_t *w = d->words;
    const uint32_t stamp = order(d);
    if (!stamp || !inc(d, &w[P1_W_N_CANCEL])) return false;
    d->live = (struct p1_owner){0};
    w[P1_W_FENCE_ORD] = stamp;
    w[P1_W_STOP] = P1_CANCELLED; /* this private derivative's verified withdrawal, not SUCCESS */
    w[P1_W_TERMINAL] = r->old.ticket;
    return true;
}

void p1_set_done(mm_pcm1 *d, bool ok)
{
    const uint32_t key = p1_platform_lock();
    if (!d->pending_alt || !ok || (d->next_alt && !d->words[P1_W_FIRST_TICKET]))
        d->words[P1_W_FAULT] |= P1_F_GUARD;
    d->pending_alt = false;
    evaluate_stop(d);
    p1_platform_unlock(key);
}

static void evaluate_stop(mm_pcm1 *d)
{
    uint32_t *const w = d->words;
    if (d->pending_alt || w[P1_W_STOP] != P1_PENDING) return;
    const struct p1_hw hw = p1_platform_hw(d);
    const uint64_t now = p1_platform_us(d);
    p1_stop_result disposition = P1_PENDING;
    const uint32_t old = w[P1_W_ENTRY];
    const bool clear = clean(d, hw);
    if (!w[P1_W_FAULT] && clear && old && old == w[P1_W_LAST_IRQ] &&
        old == w[P1_W_LAST_SW]) {
        disposition = P1_COMPLETED;
    } else if (!w[P1_W_FAULT] && clear && !old && d->quiet_at_stop) {
        disposition = P1_QUIESCENT;
    } else if (w[P1_W_FAULT] || (hw.stable && owned(hw)) ||
               now < d->stop_us || now - d->stop_us >= P1_STOP_DEADLINE_US) {
        disposition = P1_RETIRE_BLOCKED;
    }
    if (disposition == P1_PENDING) return;
    w[P1_W_FENCE_ORD] = order(d);
    w[P1_W_FENCE_OWN] = owned(hw);
    w[P1_W_FENCE_STATUS] = hw.pending ? 1u : 0u;
    w[P1_W_FENCE_REFS] = unresolved(d);
    if (disposition == P1_COMPLETED) {
        w[P1_W_TERMINAL] = old;
        w[P1_W_TERMINAL_IRQ] = w[P1_W_LAST_IRQ];
        w[P1_W_TERMINAL_SW] = w[P1_W_LAST_SW];
    }
    w[P1_W_STOP] = disposition;
}

void mm_pcm1_service(mm_pcm1 *d)
{
    if (!d->ready) return;
    p1_platform_task(d);
    const uint32_t key = p1_platform_lock();
    const uint32_t *const w = d->words;
    if (w[P1_W_N_ARM] != w[P1_W_PRELOAD] || w[P1_W_N_ARM] < w[P1_W_N_HW] ||
        w[P1_W_N_HW] < w[P1_W_N_SW] || w[P1_W_N_HW] - w[P1_W_N_SW] != refs(d) ||
        w[P1_W_N_ARM] - w[P1_W_N_HW] < w[P1_W_N_CANCEL] ||
        w[P1_W_N_ARM] - w[P1_W_N_HW] - w[P1_W_N_CANCEL] != (d->live.ticket ? 1u : 0u)) {
        d->words[P1_W_FAULT] |= P1_F_ACCOUNT;
    }
    evaluate_stop(d);
    p1_platform_unlock(key);
}

