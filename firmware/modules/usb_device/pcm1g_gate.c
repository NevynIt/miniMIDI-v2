#include "core.h"

#include <string.h>

_Static_assert(G_UNSAFE == 31 && G_BYTES == 4 * (G_UNSAFE + 1), "G1S1 layout");

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | ((uint16_t)p[1] << 8)); }

bool p1g_reserved(const void *setup)
{
    const uint8_t *p = setup;
    return p && p[0] == 0x40 && p[1] == 0x5e;
}

bool p1g_next(const void *setup)
{
    static const uint8_t exact[8] = {0x01,0x0b,1,0,1,0,0,0};
    return setup && memcmp(setup, exact, sizeof exact) == 0;
}

bool p1g_read_shape(const void *setup)
{
    const uint8_t *p = setup;
    return p && p[0] == 0xc0 && p[1] == 0x51 && le16(p+2) && le16(p+4) == 0x0201 &&
           le16(p+6) == G_BYTES;
}

void p1g_fail(mm_pcm1 *d, enum g_failure why)
{
    struct p1g_gate *g = &d->gate;
    if (!g->failure) g->failure = (uint32_t)why;
    if (g->gate != G_SPENT) g->gate = G_FAILED;
    g->priming = false;
    ep0obs_break(&g->ep, E0_CROSSING);
}

void p1g_lifecycle(mm_pcm1 *d)
{
    if (d->gate.gate != G_CLOSED) p1g_fail(d, G_CONFIG_OR_RESET);
}

static bool bound(const mm_pcm1 *d, uint32_t cfg)
{
    const struct p1g_gate *g = &d->gate;
    return cfg == 1 && g->cfg == cfg && g->cookie && g->epoch && g->epoch == g->ep.epoch &&
           g->reset == d->words[P1_W_RESET] && g->mount == d->words[P1_W_MOUNT] &&
           d->words[P1_W_CONFIG] == cfg && g->reset && g->mount;
}

static bool window(mm_pcm1 *d, uint64_t now)
{
    struct p1g_gate *g = &d->gate;
    if (!g->setup_us || now < g->last_us || now < g->setup_us ||
        now - g->setup_us >= G_DEADLINE_US) {
        p1g_fail(d, G_EXPIRY_OR_CLOCK);
        return false;
    }
    g->last_us = now;
    return true;
}

static void ep_failure(mm_pcm1 *d)
{
    struct p1g_gate *g = &d->gate;
    if (g->gate == G_TRACKING && g->ep.phase == E0_FAILED)
        p1g_fail(d, g->ep.fault == E0_TIMEOUT ? G_EXPIRY_OR_CLOCK : G_EP0_UNATTRIBUTED);
}

void p1g_tick(mm_pcm1 *d, uint64_t now)
{
    if (d->gate.gate == G_TRACKING || d->gate.gate == G_ELIGIBLE)
        (void)window(d, now);
}

void p1g_edge(mm_pcm1 *d, bool setup, bool reset, bool dirty, bool ambiguous, uint64_t now)
{
    struct p1g_gate *g = &d->gate;
    if (!setup && !reset && !ambiguous) return;
    if (setup) {
        g->dirty_setup = dirty || reset || ambiguous || g->ep.pending != 0;
        if (g->dirty_setup && g->used_reply) g->blocked_reply = true;
    }
    if ((reset || ambiguous) && g->used_reply && (dirty || g->ep.pending))
        g->blocked_reply = true;
    ep0obs_edge(&g->ep, setup, reset, dirty || ambiguous);
    if (reset) p1g_lifecycle(d);
    else if (ambiguous && (g->gate == G_TRACKING || g->gate == G_ELIGIBLE || g->priming))
        p1g_fail(d, G_EP0_UNATTRIBUTED);
    else if (setup && g->gate == G_ELIGIBLE &&
             (g->dirty_setup || g->next_seq || !window(d, now))) {
        if (g->gate == G_ELIGIBLE) p1g_fail(d, G_NEXT_SETUP);
    } else if (setup && g->priming) {
        p1g_fail(d, G_NEXT_SETUP);
    }
    ep_failure(d);
}

uint32_t p1g_capture(mm_pcm1 *d, const void *setup, bool coherent, uint64_t now)
{
    struct p1g_gate *g = &d->gate;
    const uint32_t tag = g->ep.setup_seq;
    if (!coherent || !tag) {
        g->ep.unsafe_history = true;
        g->dirty_setup = true;
        if (g->used_reply) g->blocked_reply = true;
    }
    if (p1g_reserved(setup)) {
        const uint16_t key = ep0obs_key(setup);
        if (!key || g->gate != G_CLOSED) {
            p1g_fail(d, G_FORMAT_OR_REPLAY);
        } else {
            g->gate = G_TRACKING;
            g->key = key;
            g->grant_seq = tag;
            g->setup_us = g->last_us = now;
            g->epoch = g->ep.epoch;
            g->cfg = d->words[P1_W_CONFIG];
            g->reset = d->words[P1_W_RESET];
            g->mount = d->words[P1_W_MOUNT];
            if (!tag || tag >= UINT32_MAX - 2u || g->epoch == UINT32_MAX) p1g_fail(d, G_LIMIT);
            else if (!now || now > UINT64_MAX - G_DEADLINE_US) p1g_fail(d, G_EXPIRY_OR_CLOCK);
            else if (!coherent || g->dirty_setup || !ep0obs_capture(&g->ep, setup, now))
                p1g_fail(d, G_EP0_UNATTRIBUTED);
            else if (!bound(d, g->cfg)) p1g_fail(d, G_CONFIG_OR_RESET);
        }
    } else if (g->gate == G_ELIGIBLE) {
        if (!coherent || !p1g_next(setup) || tag != g->grant_seq + 1u ||
            g->dirty_setup || g->ep.unsafe_history || g->next_seq)
            p1g_fail(d, G_NEXT_SETUP);
        else if (!bound(d, g->cfg)) p1g_fail(d, G_CONFIG_OR_RESET);
        else if (window(d, now)) g->next_seq = tag;
    }
    return coherent ? tag : 0;
}

void p1g_queue(mm_pcm1 *d, enum ep0obs_event e, bool ok, uint32_t tag, const void *setup, bool shape)
{
    struct p1g_gate *g = &d->gate;
    if (e == E0_EV_SETUP) shape = shape && ep0obs_matches(&g->ep, setup);
    if (e == E0_EV_RESET) p1g_lifecycle(d);
    if (g->gate == G_ELIGIBLE) {
        if (!ok || e != E0_EV_SETUP || !tag || tag != g->next_seq ||
            g->next_enqueued || !p1g_next(setup) || g->ep.pending)
            p1g_fail(d, G_EP0_UNATTRIBUTED);
        else g->next_enqueued = true;
    } else if (!ok && g->priming) {
        p1g_fail(d, G_EP0_UNATTRIBUTED);
    }
    if (!ok && g->used_reply) g->blocked_reply = true;
    ep0obs_enqueued(&g->ep, e, ok, tag, shape);
    if (e == E0_EV_TRANSFER && g->ep.phase == E0_QUEUED) g->flags |= G_M_QUEUE;
    ep_failure(d);
}

bool p1g_pop(mm_pcm1 *d, enum ep0obs_event e, uint32_t tag, const void *setup, bool shape)
{
    struct p1g_gate *g = &d->gate;
    if (e == E0_EV_SETUP) shape = shape && ep0obs_matches(&g->ep, setup);
    const bool match = ep0obs_dequeued(&g->ep, e, tag, shape);
    if (g->gate == G_ELIGIBLE) {
        if (e != E0_EV_SETUP || !tag || tag != g->next_seq || g->ep.pending ||
            !g->next_enqueued || g->next_popped || !p1g_next(setup) || g->ep.unsafe_history)
            p1g_fail(d, G_EP0_UNATTRIBUTED);
        else g->next_popped = true;
    }
    ep_failure(d);
    return match && e == E0_EV_TRANSFER;
}

void p1g_skip(mm_pcm1 *d, uint32_t tag)
{
    const struct p1g_gate *g = &d->gate;
    if ((g->gate == G_TRACKING && tag == g->grant_seq) || g->gate == G_ELIGIBLE)
        p1g_fail(d, G_EP0_UNATTRIBUTED);
}

void p1g_dispatch(mm_pcm1 *d, uint32_t tag, const void *setup, bool idle, uint8_t cfg, uint64_t now)
{
    struct p1g_gate *g = &d->gate;
    g->dispatch_seq = tag;
    if (g->gate == G_TRACKING) {
        if (!tag || tag != g->grant_seq || !ep0obs_matches(&g->ep, setup)) {
            p1g_fail(d, G_EP0_UNATTRIBUTED);
        } else if (!bound(d, cfg)) {
            p1g_fail(d, G_CONFIG_OR_RESET);
        } else if (!p1_pristine_locked(d)) {
            p1g_fail(d, G_PCM_OR_CLASS);
        } else if (window(d, now)) {
            ep0obs_stage(&g->ep, tag, idle, cfg, now);
            if (g->ep.phase == E0_STAGE) g->flags |= G_M_STAGE;
            ep_failure(d);
        }
    } else if (g->gate == G_ELIGIBLE) {
        if (tag != g->next_seq || !p1g_next(setup) || !idle || g->ep.pending ||
            tag != g->ep.setup_seq || !g->next_popped)
            p1g_fail(d, G_NEXT_SETUP);
        else if (!bound(d, cfg)) p1g_fail(d, G_CONFIG_OR_RESET);
        else (void)window(d, now);
    }
}

void p1g_dispatch_end(mm_pcm1 *d, bool handled)
{
    struct p1g_gate *g = &d->gate;
    if (g->gate == G_TRACKING && (!handled || g->ep.phase < E0_ARMED || g->ep.phase > E0_QUEUED))
        p1g_fail(d, G_EP0_UNATTRIBUTED);
    if (g->gate == G_ELIGIBLE) p1g_fail(d, G_NEXT_SETUP);
    g->dispatch_seq = 0;
}

void p1g_status_begin(mm_pcm1 *d, const void *setup, bool idle, uint64_t now)
{
    struct p1g_gate *g = &d->gate;
    if (g->gate != G_TRACKING) return;
    if (g->dispatch_seq != g->grant_seq || !bound(d, g->cfg)) p1g_fail(d, G_EP0_UNATTRIBUTED);
    else if (window(d, now)) {
        (void)ep0obs_begin(&g->ep, setup, idle, now);
        ep_failure(d);
    }
}

void p1g_status_bank(mm_pcm1 *d, bool valid, bool crossing)
{
    struct p1g_gate *g = &d->gate;
    if (g->gate == G_TRACKING && g->ep.phase == E0_SUBMIT && valid) g->flags |= G_M_BANK;
    ep0obs_publish(&g->ep, valid, crossing);
    ep_failure(d);
}

void p1g_status_submitted(mm_pcm1 *d, bool ok, bool crossing)
{
    ep0obs_submitted(&d->gate.ep, ok, crossing);
    ep_failure(d);
}

uint32_t p1g_status_irq(mm_pcm1 *d, bool valid, bool crossing, uint64_t now)
{
    const uint32_t tag = ep0obs_irq(&d->gate.ep, valid, crossing, now);
    ep_failure(d);
    return tag;
}

bool p1g_status_done(mm_pcm1 *d, uint32_t tag, bool success, bool crossing)
{
    struct p1g_gate *g = &d->gate;
    if (g->gate != G_TRACKING) return false;
    if (!success || crossing || g->ep.phase != E0_IRQ || !tag || tag != g->grant_seq) {
        p1g_fail(d, G_EP0_UNATTRIBUTED);
        return false;
    }
    g->flags |= G_M_HW;
    return true;
}

void p1g_status_context(mm_pcm1 *d, const void *setup, bool good)
{
    struct p1g_gate *g = &d->gate;
    if (g->ep.phase != E0_CONSUME) return;
    if (!good) p1g_fail(d, G_EP0_UNATTRIBUTED);
    else ep0obs_context(&g->ep, setup);
    ep_failure(d);
}

void p1g_status_finish(mm_pcm1 *d, bool ok, bool idle, uint8_t cfg, uint64_t now)
{
    struct p1g_gate *g = &d->gate;
    if (g->gate != G_TRACKING) return;
    if (ok && g->ep.phase == E0_CONSUME && g->ep.matched_context) g->flags |= G_M_CONSUME;
    ep0obs_finish(&g->ep, ok, idle, cfg, now);
    ep_failure(d);
    if (g->gate != G_TRACKING) return;
    if (g->ep.phase != E0_OBSERVED) { p1g_fail(d, G_EP0_UNATTRIBUTED); return; }
    if (!window(d, now)) return;
    if (!bound(d, cfg)) { p1g_fail(d, G_CONFIG_OR_RESET); return; }
    if (!p1_pristine_locked(d)) { p1g_fail(d, G_PCM_OR_CLASS); return; }
    if (g->flags != (G_M_STAGE|G_M_BANK|G_M_HW|G_M_QUEUE|G_M_CONSUME) ||
        g->ep.unsafe_history || g->ep.pending || g->ep.setup_seq != g->grant_seq ||
        g->ep.tag != g->grant_seq || !g->grant_seq || g->decisions) {
        p1g_fail(d, G_EP0_UNATTRIBUTED);
        return;
    }
    g->flags |= G_M_CLEAN;
    g->terminal = g->ep.tag;
    g->terminal_us = now;
    g->arms_terminal = d->words[P1_W_N_ARM];
    g->grant_ord = ++g->decisions;
    g->gate = G_ELIGIBLE;
}

bool p1g_spend(mm_pcm1 *d, const void *setup, bool idle, uint8_t cfg, uint64_t now)
{
    struct p1g_gate *g = &d->gate;
    if (!p1g_next(setup)) return false;
    if (g->gate == G_CLOSED) {
        if (g->denied == UINT32_MAX) p1g_fail(d, G_LIMIT);
        else ++g->denied;
        return false;
    }
    if (g->gate != G_ELIGIBLE) {
        if (g->gate == G_SPENT) p1_refuse_locked(d);
        return false;
    }
    if (!window(d, now)) return false;
    if (!bound(d, cfg)) { p1g_fail(d, G_CONFIG_OR_RESET); return false; }
    if (!idle || g->ep.pending || g->ep.unsafe_history || !g->next_popped || !g->next_enqueued ||
        !g->terminal || g->dispatch_seq != g->next_seq || g->next_seq != g->grant_seq + 1u ||
        g->ep.setup_seq != g->next_seq || g->decisions != 1) {
        p1g_fail(d, G_NEXT_SETUP);
        return false;
    }
    if (!p1_pristine_locked(d)) { p1g_fail(d, G_PCM_OR_CLASS); return false; }
    g->consume_seq = g->next_seq;
    g->consume_us = now;
    g->arms_consume = d->words[P1_W_N_ARM];
    g->consume_ord = ++g->decisions;
    g->gate = G_SPENT;
    g->priming = true;
    return true;
}

bool p1g_prime(mm_pcm1 *d, bool crossing, uint64_t now)
{
    struct p1g_gate *g = &d->gate;
    if (g->gate != G_SPENT || !g->consume_seq || !g->start_ord) return false;
    if (g->first_ticket) return true; /* all later packets use the original PCM fence */
    if (!g->priming || g->failure) return false;
    if (now < g->consume_us || now < g->last_us) p1g_fail(d, G_EXPIRY_OR_CLOCK);
    else if (!bound(d, g->cfg)) p1g_fail(d, G_CONFIG_OR_RESET);
    else if (crossing || g->ep.pending || g->ep.unsafe_history || g->ep.setup_seq != g->consume_seq)
        p1g_fail(d, G_EP0_UNATTRIBUTED);
    else return true;
    return false;
}

void p1g_class_result(mm_pcm1 *d, bool ok)
{
    if (!ok || !d->gate.first_ticket) p1g_fail(d, G_PCM_OR_CLASS);
}

static void split(uint32_t *p, uint64_t n) { p[0]=(uint32_t)n; p[1]=(uint32_t)(n >> 32); }

bool p1g_snapshot(mm_pcm1 *d, const void *setup, bool idle, uint8_t cfg, uint64_t now)
{
    struct p1g_gate *g = &d->gate;
    if (!p1g_read_shape(setup) || cfg != 1 || d->words[P1_W_CONFIG] != cfg ||
        !idle || g->ep.pending || !g->dispatch_seq || g->dispatch_seq != g->ep.setup_seq ||
        g->dirty_setup || g->blocked_reply || g->gate == G_ELIGIBLE) return false;
    g->used_reply = true;
    const uint8_t *p = setup;
    uint32_t w[G_UNSAFE+1] = {
        [G_MAGIC]=UINT32_C(0x31533147), [G_TAG]=le16(p+2),
        [G_SETUP_SEQ]=g->dispatch_seq, [G_RESET_EPOCH]=g->ep.epoch,
        [G_P1_RESET]=d->words[P1_W_RESET], [G_P1_MOUNT]=d->words[P1_W_MOUNT], [G_CONFIG]=cfg,
        [G_STATE]=g->gate, [G_FAILURE]=g->failure, [G_DENIED]=g->denied,
        [G_K]=g->key, [G_GRANT_SEQ]=g->grant_seq, [G_TERMINAL_TICKET]=g->terminal,
        [G_CONSUME_SEQ]=g->consume_seq, [G_GRANT_ORD]=g->grant_ord, [G_CONSUME_ORD]=g->consume_ord,
        [G_ARMS_TERMINAL]=g->arms_terminal, [G_ARMS_CONSUME]=g->arms_consume,
        [G_START_ORD]=g->start_ord, [G_FIRST_TICKET]=g->first_ticket, [G_FLAGS]=g->flags,
        [G_UNSAFE]=g->ep.unsafe_history ? 1u : 0u
    };
    split(w+G_COOKIE_LO,g->cookie); split(w+G_NOW_LO,now); split(w+G_SETUP_US,g->setup_us);
    split(w+G_TERMINAL_US,g->terminal_us); split(w+G_CONSUME_US,g->consume_us);
    for (unsigned i=0; i<=G_UNSAFE; ++i)
        for (unsigned j=0; j<4; ++j) g->reply[4*i+j]=(uint8_t)(w[i] >> (8*j));
    return true;
}
