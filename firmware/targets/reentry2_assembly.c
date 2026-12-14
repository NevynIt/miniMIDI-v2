#include "assembly.h"

enum {
    NONE, B_ON, OLD_HOLD, OLD_ON, OLD_OFF, OLD_CLOSE,
    INJECT_STALE, NEW_ON, NEW_OFF, B_OFF
};
enum {
    BAD_BOOT = 1, BAD_ORDER, BAD_BIND, BAD_NOTE, BAD_SINK, BAD_ROUTER,
    BAD_CAPACITY, BAD_CUT, BAD_REPLAY
};

static const mm1_addr main_addr = { MM1_BASE, MM1_MAIN };
static const mm1_addr b_addr = { MM1_BASE, MM1_FIXTURE_ROUTE_B };

static mm1_handle handle(uint16_t port, uint32_t gen) {
    return (mm1_handle){{MM1_BASE, port}, gen};
}

static bool same(mm1_handle a, mm1_handle b) {
    return a.id.board == b.id.board && a.id.port == b.id.port && a.gen == b.gen;
}

static bool same_note(mm1_note a, mm1_note b) {
    return a.status == b.status && a.key == b.key && a.velocity == b.velocity;
}

static uint32_t packed(mm1_note n) {
    return ((uint32_t)n.status << 16) | ((uint32_t)n.key << 8) | n.velocity;
}

static bool fail(mm2_assembly *a, uint32_t fault) {
    if (!a->local.sticky_fault) a->local.sticky_fault = fault;
    a->local.phase = MM2_P_FAIL;
    return false;
}

static bool row(mm2_assembly *a, uint32_t op, uint32_t p, uint32_t g,
                uint32_t q, uint32_t j, uint32_t v) {
    if (a->local.sticky_fault) return false;
    if (a->local.nrow >= MM2_ROWS) return fail(a, BAD_CAPACITY);
    a->local.rows[a->local.nrow++] = (mm2_row){{op, p, g, q, j, v}};
    return true;
}

/* The receiver owns its observable sounding bitmap; no private Router ledger read. */
static bool accept_local(mm2_assembly *a, mm1_note n) {
    mm1_note want;
    uint32_t bit;
    bool on;
    switch (a->cause) {
    case B_ON:      want = (mm1_note){0x91,65,56}; bit = 2; on = true; break;
    case OLD_HOLD:  want = (mm1_note){0x90,72,81}; bit = 1; on = true; break;
    case OLD_CLOSE: want = (mm1_note){0x80,72,0};  bit = 1; on = false; break;
    case B_OFF:     want = (mm1_note){0x81,65,19}; bit = 2; on = false; break;
    default: return false;
    }
    if (!same_note(n, want) || ((a->local.x_mask & bit) != 0) == on) return false;
    a->local.x_mask ^= bit;
    return true;
}

static mm1_send sink(void *ctx, mm1_handle dst, mm1_note note) {
    mm2_assembly *a = ctx;
    if (a->cause == INJECT_STALE) {
        if (a->local.stale_sink_calls != UINT32_MAX) ++a->local.stale_sink_calls;
        (void)fail(a, BAD_REPLAY);
        return MM1_INVALID;
    }
    if (a->local.sticky_fault || a->cause == NONE || a->sink_calls++ ||
        a->local.nrow >= MM2_ROWS) {
        (void)fail(a, BAD_SINK);
        return MM1_INVALID;
    }

    uint32_t op;
    if (same(dst, handle(MM1_FIXTURE_SINK, 1))) {
        if (!accept_local(a, note)) {
            (void)fail(a, BAD_SINK);
            return MM1_INVALID;
        }
        op = MM2_X_OK;
    } else if (a->tx_gen && same(dst, handle(MM1_MUSIC_TX, a->tx_gen)) &&
               (a->cause == OLD_ON || a->cause == OLD_OFF ||
                a->cause == NEW_ON || a->cause == NEW_OFF)) {
        const mm1_send sent = mm2_device_send(&a->device, dst, note);
        if (sent != MM1_ACCEPTED) {
            (void)fail(a, BAD_SINK);
            return sent;
        }
        op = MM2_TX_OK;
    } else {
        (void)fail(a, BAD_SINK);
        return MM1_INVALID;
    }
    if (!row(a, op, a->cause_source.id.port, a->cause_source.gen,
             dst.id.port, dst.gen, packed(note))) return MM1_INVALID;
    ++a->sink_accepts;
    return MM1_ACCEPTED;
}

static void begin(mm2_assembly *a, unsigned cause, mm1_handle source) {
    a->cause = cause;
    a->cause_source = source;
    a->sink_calls = a->sink_accepts = 0;
}

static bool end(mm2_assembly *a, mm1_flow result, mm1_flow want, unsigned accepts) {
    a->cause = NONE;
    if (a->local.sticky_fault) return false;
    if (result != want || a->sink_calls != accepts || a->sink_accepts != accepts)
        return fail(a, BAD_ROUTER);
    return true;
}

static bool apply(void *ctx, mm1_addr addr, bool enable) {
    mm2_assembly *a = ctx;
    return mm1_router_gate(&a->router, addr, enable);
}

static mm1_state read_route(void *ctx) {
    mm2_assembly *a = ctx;
    return mm1_session_read(&a->session);
}

static bool main_enabled(mm1_state s) {
    return s.addr.node == MM1_BASE && s.addr.route == MM1_MAIN &&
           s.intent == 1 && s.rev == 1 && s.enabled;
}

static bool map_main(mm2_assembly *a, uint16_t dst, int8_t delta) {
    return mm1_router_define(&a->router, (mm1_rule){
        main_addr, {MM1_BASE, MM1_MUSIC_RX}, {MM1_BASE, dst}, delta
    });
}

static bool attach(void *ctx, mm1_handle h) {
    mm2_assembly *a = ctx;
    const bool before_arm = a->local.phase == MM2_P_IDLE && !a->local.token;
    const bool fresh = a->local.phase == MM2_P_CUT && a->local.old_gen < UINT32_MAX &&
                       h.gen == a->local.old_gen + 1 && !a->local.slot_full &&
                       a->local.cancelled == 1 && a->local.x_mask == 2;
    const bool tx = h.id.port == MM1_MUSIC_TX;
    const bool expected = tx ? !a->tx_gen && !a->rx_gen
                             : h.id.port == MM1_MUSIC_RX && !a->rx_gen && a->tx_gen == h.gen;
    if ((!before_arm && !fresh) || !expected || h.id.board != MM1_BASE || !h.gen ||
        (fresh && a->local.nrow >= MM2_ROWS) || !mm1_router_attach(&a->router, h))
        return fail(a, BAD_BIND);
    if (tx) a->tx_gen = h.gen;
    else a->rx_gen = h.gen;
    return !fresh || row(a, MM2_ATTACH, h.id.port, h.gen, 0, 0, 0);
}

static mm1_flow detach(void *ctx, mm1_handle h) {
    mm2_assembly *a = ctx;
    const bool tx = h.id.port == MM1_MUSIC_TX;
    const bool before_arm = a->local.phase == MM2_P_IDLE && !a->local.token;
    const bool cut = a->local.phase == MM2_P_CUT && a->local.cancelled == 1 &&
                     !a->local.slot_full && h.gen == a->local.old_gen;
    const bool expected = h.gen && (tx ? same(h, handle(MM1_MUSIC_TX, a->tx_gen))
                                       : !a->tx_gen && same(h, handle(MM1_MUSIC_RX, a->rx_gen)));
    if ((!before_arm && !cut) || !expected ||
        (cut && !row(a, MM2_DETACH, h.id.port, h.gen, 0, 0, 0))) {
        (void)fail(a, BAD_BIND);
        return MM1_REFUSED;
    }

    if (tx) a->tx_gen = 0;
    else a->rx_gen = 0;
    const bool release_a = cut && !tx;
    begin(a, release_a ? OLD_CLOSE : NONE, h);
    const mm1_flow result = mm1_router_detach(&a->router, h);
    if (!end(a, result, MM1_OK, release_a ? 1u : 0u)) return MM1_REFUSED;
    if (release_a && a->local.x_mask != 2) {
        (void)fail(a, BAD_SINK);
        return MM1_REFUSED;
    }
    return result;
}

static bool internal_b(mm2_assembly *a, bool on, uint64_t time_us) {
    const mm1_event e = {
        {{MM1_BASE, MM1_FIXTURE_B}, 1}, time_us,
        on ? (mm1_note){0x91,65,56} : (mm1_note){0x81,65,19}
    };
    begin(a, on ? B_ON : B_OFF, e.src);
    return end(a, mm1_router_ingest(&a->router, e), MM1_OK, 1);
}

static bool arm(void *ctx, uint64_t token, uint32_t gen) {
    mm2_assembly *a = ctx;
    if (a->local.phase != MM2_P_IDLE || a->local.token || !token || !gen ||
        gen != a->rx_gen || gen != a->tx_gen || a->local.nrow || a->local.x_mask ||
        !main_enabled(read_route(a))) return fail(a, BAD_ORDER);
    if (!internal_b(a, true, 0) || a->local.x_mask != 2) return fail(a, BAD_SINK);
    a->local.token = token;
    a->local.old_gen = gen;
    a->local.phase = MM2_P_ARMED;
    return true;
}

static mm1_flow refused(mm2_assembly *a, uint32_t fault) {
    (void)fail(a, fault);
    return MM1_REFUSED;
}

static mm1_flow ingest(void *ctx, mm1_event e) {
    mm2_assembly *a = ctx;
    const uint32_t count = a->local.wire_router_calls;
    const uint32_t phase = a->local.phase;
    if (!a->local.token || !a->rx_gen || a->tx_gen != a->rx_gen ||
        !same(e.src, handle(MM1_MUSIC_RX, a->rx_gen))) return refused(a, BAD_ORDER);
    if (!row(a, MM2_RX, e.src.id.port, e.src.gen, 0, 0, packed(e.note))) return MM1_REFUSED;

    unsigned cause;
    mm1_note want;
    if (phase == MM2_P_ARMED && count == 0) {
        cause = OLD_HOLD; want = (mm1_note){0x90,60,81};
    } else if (phase == MM2_P_EDITED && count == 1) {
        cause = OLD_ON; want = (mm1_note){0x90,63,43};
    } else if (phase == MM2_P_EDITED && count == 2) {
        cause = OLD_OFF; want = (mm1_note){0x80,63,17};
    } else if (phase == MM2_P_REBOUND && count == 3) {
        cause = NEW_ON; want = (mm1_note){0x90,60,55};
    } else if (phase == MM2_P_REBOUND && count == 4) {
        cause = NEW_OFF; want = (mm1_note){0x80,60,33};
    } else if (phase == MM2_P_READY && count == 3) {
        if (!same_note(e.note, (mm1_note){0x9F,50,19}) || a->local.x_mask != 3 ||
            a->local.staged || a->local.slot_full || e.src.gen != a->local.old_gen ||
            !e.rx_us) return refused(a, BAD_CUT);
        if (!row(a, MM2_STAGE, e.src.id.port, e.src.gen, 0, 0, packed(e.note)))
            return MM1_REFUSED;
        a->slot = a->audit = e;
        a->local.saved_us = e.rx_us;
        a->local.staged = a->local.slot_full = 1;
        a->local.phase = MM2_P_CUT;
        return MM1_OK;
    } else {
        return refused(a, BAD_ORDER);
    }
    if (!same_note(e.note, want)) return refused(a, BAD_NOTE);

    ++a->local.wire_router_calls;
    begin(a, cause, e.src);
    if (!end(a, mm1_router_ingest(&a->router, e), MM1_OK, 1)) return MM1_REFUSED;
    if (cause == OLD_HOLD) {
        if (a->local.x_mask != 3 || !map_main(a, MM1_MUSIC_TX, 7) ||
            !row(a, MM2_REDEFINE, MM1_MAIN, MM1_MUSIC_RX, MM1_MUSIC_TX, 0, 7))
            return refused(a, BAD_ROUTER);
        a->local.phase = MM2_P_EDITED;
    } else if (cause == OLD_OFF) {
        a->local.phase = MM2_P_READY;
    } else if (cause == NEW_OFF) {
        if (a->local.x_mask != 2 ||
            !row(a, MM2_B_BEFORE_OFF, MM1_FIXTURE_B, 1, MM1_FIXTURE_SINK, 1,
                 a->local.x_mask) ||
            !internal_b(a, false, e.rx_us) || a->local.x_mask)
            return refused(a, BAD_SINK);
        a->local.phase = MM2_P_DONE;
    }
    return MM1_OK;
}

static bool cut_pending(void *ctx) {
    const mm2_assembly *a = ctx;
    return a->local.phase == MM2_P_CUT && a->local.slot_full == 1;
}

static void cut(void *ctx) {
    mm2_assembly *a = ctx;
    if (!cut_pending(a) || a->local.cancelled || a->local.staged != 1) {
        (void)fail(a, BAD_CUT);
        return;
    }
    const mm1_event e = a->slot;
    if (!row(a, MM2_CANCEL, e.src.id.port, e.src.gen, 0, 0, packed(e.note))) return;
    a->slot = (mm1_event){0};
    a->local.slot_full = 0;
    a->local.cancelled = 1;
}

static void rebound(void *ctx, uint32_t gen) {
    mm2_assembly *a = ctx;
    const mm1_event e = a->audit;
    if (a->local.phase != MM2_P_CUT || !gen || a->local.old_gen == UINT32_MAX ||
        gen != a->local.old_gen + 1 || gen != a->rx_gen || gen != a->tx_gen ||
        a->local.x_mask != 2 || a->local.cancelled != 1 || a->local.slot_full ||
        a->local.injected || !same(e.src, handle(MM1_MUSIC_RX, a->local.old_gen)) ||
        !e.rx_us || e.rx_us != a->local.saved_us || !main_enabled(read_route(a))) {
        (void)fail(a, BAD_REPLAY);
        return;
    }
    a->local.replay_us = e.rx_us;
    a->local.injected = 1;
    begin(a, INJECT_STALE, e.src);
    const mm1_flow result = mm1_router_ingest(&a->router, e);
    if (!end(a, result, MM1_STALE, 0)) return;
    if (!row(a, MM2_STALE, e.src.id.port, e.src.gen, 0, (uint32_t)result, packed(e.note))) return;
    a->local.phase = MM2_P_REBOUND;
}

static void snapshot(void *ctx, mm2_local *out) {
    const mm2_assembly *a = ctx;
    *out = a->local;
}

bool mm2_boot(mm2_assembly *a) {
    mm1_router_init(&a->router, (mm1_sink){a, sink});
    if (!map_main(a, MM1_FIXTURE_SINK, 12) ||
        !mm1_router_define(&a->router, (mm1_rule){
            b_addr, {MM1_BASE, MM1_FIXTURE_B}, {MM1_BASE, MM1_FIXTURE_SINK}, 0
        }) ||
        !mm1_router_attach(&a->router, handle(MM1_FIXTURE_B, 1)) ||
        !mm1_router_attach(&a->router, handle(MM1_FIXTURE_SINK, 1)) ||
        !mm1_router_gate(&a->router, b_addr, true)) return fail(a, BAD_BOOT);

    mm1_session_init(&a->session, (mm1_gate){a, apply});
    const mm1_result r = mm1_session_edit(&a->session, (mm1_edit){main_addr, 1, 0, true});
    if (r.code != MM1_APPLIED || r.request_intent != 1 ||
        !main_enabled(r.committed) || !main_enabled(read_route(a))) return fail(a, BAD_BOOT);

    return mm2_device_init(&a->device, (mm2_links){
        .io = {a, attach, detach, ingest, read_route},
        .arm = arm, .cut_pending = cut_pending, .cut = cut,
        .rebound = rebound, .snapshot = snapshot
    });
}

void mm2_tick(mm2_assembly *a) {
    mm2_device_service(&a->device);
    if (mm1_router_retry(&a->router) != MM1_OK) (void)fail(a, BAD_ROUTER);
}
