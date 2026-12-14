#include "withdraw.h"

#include <string.h>

/* FC0 evidence is required by native setup; generous margin above E16 and
   near 48 MHz input. Math checked at 64 bits, not a cached clock_get_hz(). */
bool wd_matches_b2_clock(uint32_t chip, uint32_t rev, uint32_t sys_khz, uint32_t usb_khz)
{
    return chip == UINT32_C(0x20002927) && rev == 2u &&
           usb_khz >= 47900u && usb_khz <= 48100u &&
           sys_khz >= 60000u && (uint64_t)sys_khz * 10u >= (uint64_t)usb_khz * 11u;
}

void wd_fail(struct wd_record *r, enum wd_fault why, struct wd_sample s)
{
    if (!r->fault) {
        r->fault = (uint32_t)why;
        r->blocked = s;
    }
    r->phase = WD_BLOCKED;
}

static bool quiet(struct wd_sample s, const struct wd_owner *o)
{
    return s.setup == o->setup && s.setup && s.config == 1 && !s.buf_status &&
           !s.nvic_pending &&
           (s.flags & (WD_Q_EMPTY|WD_BUS_QUIET|WD_CLOCK_OK|WD_USBD_STALL)) ==
           (WD_Q_EMPTY|WD_BUS_QUIET|WD_CLOCK_OK);
}

static bool armed(struct wd_sample s)
{
    return (s.flags & (WD_DCD_LIVE|WD_DCD_IDLE|WD_USBD_BUSY)) == (WD_DCD_LIVE|WD_USBD_BUSY) &&
           (s.ep_ctrl & (WD_EP_ENABLE|WD_EP_DOUBLE|UINT32_C(0x0c000000))) ==
               (WD_EP_ENABLE|UINT32_C(0x04000000)) &&
           (s.ep_ctrl & UINT32_C(0x0000ffff)) == UINT32_C(0x0180) &&
           (s.bank_ctrl >> 16) == 0 &&
           (s.bank_ctrl & (WD_BUFF_AVAIL|WD_BUFF_FULL|WD_BUFF_LEN)) ==
           (WD_BUFF_AVAIL|WD_BUFF_FULL|WD_BYTES);
}

static bool identical(struct wd_sample a, struct wd_sample b)
{
    return a.ep_ctrl == b.ep_ctrl && a.bank_ctrl == b.bank_ctrl &&
           ((a.flags ^ b.flags) & (WD_USBD_BUSY|WD_USBD_CLAIM)) == 0;
}

static bool window(uint64_t start, uint64_t prev, uint64_t now)
{
    return now >= prev && now >= start && now - start < WD_HELD_BUDGET_US;
}

static bool e1_p0_shape(const struct wd_owner *o)
{
    return o->ticket && o->epoch && o->epoch <= 15 && !o->packet &&
           o->setup && o->reset && o->mount;
}

static bool valid_p0(const uint8_t x[WD_BYTES], uint32_t epoch)
{
    const uint32_t band = ((epoch & 1u) << 15) | ((epoch >> 1u) << 12);
    for (unsigned i=0; i<WD_BYTES/2; ++i) {
        const uint32_t v = x[2*i] | ((uint32_t)x[2*i+1] << 8);
        if (v != (band | i)) return false;
    }
    return true;
}

static bool held_clear(struct wd_sample s, const struct wd_record *r)
{
    return quiet(s, &r->old) && (s.flags & (WD_DCD_LIVE|WD_DCD_IDLE)) == WD_DCD_IDLE &&
           s.ep_ctrl == (r->before.ep_ctrl & ~WD_EP_ENABLE) && !s.bank_ctrl &&
           s.abort_req == WD_ABORT_MASK && s.abort_done == WD_ABORT_MASK;
}

/* Called with the producer sealed, the one foreground owner and a short
   IRQ exclusion. Hardware can still change; every observed crossing fails.
   On failure after request, do not release an unresolved interlock here. */
bool wd_begin(struct wd_record *r, const struct wd_io *io, struct wd_owner o)
{
    struct wd_sample s = io->sample(io->ctx);
    if (r->phase == WD_BLOCKED) return false;
    if (r->attempts) { wd_fail(r, WD_EXHAUSTED, s); return false; }
    r->old = o;
    r->before = s;
    if (!(s.flags & WD_CLOCK_OK) ||
        !wd_matches_b2_clock(r->chip_id,r->revision,r->sys_khz,r->usb_khz)) {
        wd_fail(r, WD_CHIP_CLOCK, s); return false;
    }
    if (s.abort_req || s.abort_done) { wd_fail(r, WD_STALE, s); return false; }
    if (!e1_p0_shape(&o) || !armed(s) || !io->owner(io->ctx,o)) {
        wd_fail(r, WD_OWNER, s); return false;
    }
    if (!quiet(s,&o) || !io->data(io->ctx,r->before_data) ||
        !valid_p0(r->before_data,o.epoch)) { wd_fail(r, WD_CROSSING, s); return false; }
    s = io->sample(io->ctx); /* recheck after copying the actual bank */
    if (!quiet(s,&o) || !armed(s) || s.abort_req || s.abort_done || !identical(s,r->before) ||
        !io->owner(io->ctx,o) || !window(r->before.us,r->before.us,s.us)) {
        wd_fail(r, WD_CROSSING, s); return false;
    }
    r->attempts = 1;
    r->phase = WD_REQUESTED;
    r->requested_ord = ++r->order;
    const uint64_t begin = s.us;
    r->request_us = begin;
    uint64_t last = s.us;
    io->request(io->ctx);
    for (unsigned i=0; i<WD_MAX_POLLS; ++i) {
        s = io->sample(io->ctx);
        ++r->polls;
        if (!window(begin,last,s.us)) { wd_fail(r, WD_TIMEOUT,s); return false; }
        last = s.us;
        if (!quiet(s,&o) || !identical(s,r->before) || !armed(s) ||
            !io->owner(io->ctx,o) || s.abort_req != WD_ABORT_MASK ||
            (s.abort_done && s.abort_done != WD_ABORT_MASK)) {
            wd_fail(r, WD_CROSSING,s); return false;
        }
        if (!s.abort_done) continue;
        r->held = s; /* first observed assertion after two proven-clear samples */
        r->phase = WD_HELD;
        r->held_ord = ++r->order;
        if (!io->data(io->ctx,r->held_data) ||
            memcmp(r->held_data,r->before_data,WD_BYTES) != 0) {
            wd_fail(r, WD_OWNER,s); return false;
        }
        s = io->sample(io->ctx);
        if (!window(begin,last,s.us) || !quiet(s,&o) || !identical(s,r->before) ||
            !armed(s) || !io->owner(io->ctx,o) ||
            s.abort_req != WD_ABORT_MASK || s.abort_done != WD_ABORT_MASK) {
            wd_fail(r, WD_CROSSING,s); return false;
        }
        if (!io->clear_held(io->ctx,r->before.ep_ctrl,r->before.bank_ctrl)) {
            wd_fail(r, WD_WITHDRAW,io->sample(io->ctx)); return false;
        }
        s = io->sample(io->ctx);
        r->cleared = s; /* retain even if the readback did not match */
        if (!held_clear(s,r) || !io->owner(io->ctx,o) || !window(begin,last,s.us)) {
            wd_fail(r, WD_WITHDRAW,s); return false;
        }
        r->phase = WD_BUFFER_CLEARED;
        r->cleared_ord = ++r->order;
        return true;
    }
    wd_fail(r, WD_TIMEOUT,s);
    return false;
}

/* Actual Audio alt0 has already cleared its own references at its final
   callback; caller has also verified/cleared that one USBD busy owner.
   Keep the withdrawn software ticket retained until neutral readback. */
bool wd_class_closed(struct wd_record *r, const struct wd_io *io)
{
    struct wd_sample s = io->sample(io->ctx);
    if (r->phase != WD_BUFFER_CLEARED || !held_clear(s,r) ||
        (s.flags & (WD_USBD_BUSY|WD_USBD_CLAIM)) || !io->owner(io->ctx,r->old) ||
        !window(r->request_us, r->cleared.us, s.us)) {
        wd_fail(r, WD_CLASS,s); return false;
    }
    r->class_seen = 1;
    r->class_ord = ++r->order;
    if (!io->release_held(io->ctx)) {
        wd_fail(r, WD_RELEASE,io->sample(io->ctx)); return false;
    }
    s = io->sample(io->ctx);
    r->released = s;
    if (!quiet(s,&r->old) || s.abort_req || s.abort_done || s.bank_ctrl ||
        (s.flags & (WD_DCD_IDLE|WD_DCD_LIVE|WD_USBD_BUSY|WD_USBD_CLAIM)) != WD_DCD_IDLE ||
        s.ep_ctrl != r->cleared.ep_ctrl || !io->owner(io->ctx,r->old) ||
        !window(r->request_us, r->cleared.us, s.us)) {
        wd_fail(r, WD_RELEASE,s); return false;
    }
    r->verified_withdrawals = 1;
    r->released_ord = ++r->order;
    r->phase = WD_RELEASED;
    return true;
}
