#include "device_backend.h"

#include <string.h>

enum { MIDI_BUDGET = 4, OFF_MIN_US = 1000000, OFF_MAX_US = 1500000,
       RECONFIG_TIMEOUT_US = 10000000 };

static uint32_t restore_order(mm2_device *d)
{
    if (d->restore.ordinal != UINT32_MAX) ++d->restore.ordinal;
    return d->restore.ordinal;
}

static void record_fault_locked(mm2_device *d, enum mm2_fault why, enum mm2_reason where)
{
    struct mm2_restore_record *const r = &d->restore;
    if (!r->first_fault) {
        r->first_fault = (uint32_t)why;
        r->first_reason = (uint32_t)where;
        r->first_state = d->state;
        r->first_ordinal = restore_order(d);
        r->first_fault_us = mm2_backend_now(d);
    }
    d->fault |= (uint32_t)why;
}

static void fail_at_locked(mm2_device *d, enum mm2_fault why, enum mm2_reason where)
{
    record_fault_locked(d, why, where);
    d->life_bad = true;
}

static void lifecycle_bad_locked(mm2_device *d, enum mm2_fault why)
{
    fail_at_locked(d, why, MM2_R_OTHER);
}

static void fail_at(mm2_device *d, enum mm2_fault why, enum mm2_reason where)
{
    const uint32_t lock = mm2_backend_lock();
    fail_at_locked(d, why, where);
    mm2_backend_unlock(lock);
}

void mm2_fail(mm2_device *d, enum mm2_fault why)
{
    const uint32_t lock = mm2_backend_lock();
    record_fault_locked(d, why, MM2_R_OTHER);
    mm2_backend_unlock(lock);
}

void mm2_fail_lifecycle(mm2_device *d, enum mm2_fault why)
{
    const uint32_t lock = mm2_backend_lock();
    lifecycle_bad_locked(d, why);
    mm2_backend_unlock(lock);
}

void mm2_add(mm2_device *d, uint32_t *value, uint32_t n)
{
    if (UINT32_MAX - *value < n) {
        *value = UINT32_MAX;
        mm2_fail(d, MM2_F_LIMIT);
    } else {
        *value += n;
    }
}

static bool bump_locked(mm2_device *d, volatile uint32_t *n)
{
    if (*n == UINT32_MAX) {
        lifecycle_bad_locked(d, MM2_F_LIMIT);
        return false;
    }
    ++*n;
    return true;
}

static uint32_t order_locked(mm2_device *d)
{
    return bump_locked(d, &d->order) ? d->order : 0;
}

void mm2_edge_queued(mm2_device *d)
{
    const uint32_t lock = mm2_backend_lock();
    if (bump_locked(d, &d->posted)) {
        if (d->state == MM2_WAIT_FRESH && !d->life_bad && !d->fault &&
            !d->mounts && d->on_order && d->restore.idle_j_seen) {
            if (bump_locked(d, &d->queued)) d->queue_order = order_locked(d);
        } else if (d->state != MM2_BOOT) {
            fail_at_locked(d, MM2_F_EDGE, d->state == MM2_PULLUP_OFF ?
                           MM2_R_OFF_QUEUE : MM2_R_UNQUALIFIED_QUEUE);
        }
    }
    mm2_backend_unlock(lock);
}

void mm2_edge_applied(mm2_device *d)
{
    const uint32_t lock = mm2_backend_lock();
    if (d->processed >= d->posted) {
        fail_at_locked(d, MM2_F_EDGE, MM2_R_UNQUALIFIED_APPLY);
    } else if (bump_locked(d, &d->processed)) {
        if (d->state == MM2_BOOT) {
            d->initial_mount = false;
        } else if (d->state == MM2_WAIT_FRESH && !d->life_bad && !d->fault &&
                   !d->mounts && d->applied < d->queued) {
            if (bump_locked(d, &d->applied)) d->apply_order = order_locked(d);
        } else {
            fail_at_locked(d, MM2_F_EDGE, d->state == MM2_PULLUP_OFF ?
                           MM2_R_OFF_APPLY : MM2_R_UNQUALIFIED_APPLY);
            d->lost = true; /* actual processed hardware/class loss */
        }
    }
    mm2_backend_unlock(lock);
}

void mm2_edge_configured(mm2_device *d)
{
    const uint32_t lock = mm2_backend_lock();
    if (d->state == MM2_BOOT && !d->initial_mount && d->posted == d->processed) {
        d->initial_mount = true;
    } else if (d->state == MM2_WAIT_FRESH && !d->life_bad && !d->fault &&
               d->restore.idle_j_seen && !d->mounts &&
               d->posted == d->processed && d->queued && d->queued == d->applied &&
               d->on_order < d->queue_order && d->queue_order < d->apply_order) {
        d->mounts = 1;
        d->applied_at_mount = d->applied;
        d->mount_order = order_locked(d);
    } else {
        fail_at_locked(d, MM2_F_EDGE, MM2_R_MOUNT);
    }
    mm2_backend_unlock(lock);
}

void mm2_edge_loss(mm2_device *d)
{
    const uint32_t lock = mm2_backend_lock();
    if (d->state == MM2_BOOT) {
        d->initial_mount = false;
    } else {
        /* Loss notification is separate from the deliberate pull-up change.
           It never cancels an already-owed SET, nor opens class access. */
        fail_at_locked(d, MM2_F_EDGE, MM2_R_UMOUNT);
        d->lost = true;
    }
    mm2_backend_unlock(lock);
}

bool mm2_device_init(mm2_device *d, mm2_links links)
{
    if (!d || !links.io.attach || !links.io.detach || !links.io.ingest ||
        !links.io.read_route || !links.arm || !links.cut_pending ||
        !links.cut || !links.rebound || !links.snapshot) return false;
    memset(d, 0, sizeof(*d));
    d->links = links;
    d->restore.magic = UINT32_C(0x31525352); /* "RSR1", little endian */
    d->restore.version = 1;
    d->ready = mm2_backend_init(d);
    return d->ready;
}

static mm1_handle handle(const mm2_device *d, uint16_t port)
{
    return (mm1_handle){{MM1_BASE, port}, d->generation};
}

static void detach_one(mm2_device *d, uint16_t port)
{
    if (d->links.io.detach(d->links.io.ctx, handle(d, port)) != MM1_OK)
        fail_at(d, MM2_F_LINK, MM2_R_DETACH);
}

static void retire_bindings(mm2_device *d)
{
    const uint32_t lock = mm2_backend_lock();
    const bool bound = d->bound;
    d->lost = d->bound = false;
    mm2_backend_unlock(lock);
    if (!bound) return;
    mm2_cdc_discard(d);
    detach_one(d, MM1_MUSIC_TX);
    detach_one(d, MM1_MUSIC_RX);
}

bool mm2_online_locked(mm2_device *d)
{
    return d->bound && !d->life_bad && d->posted == d->processed &&
           (d->state == MM2_LIVE_OLD || d->state == MM2_LIVE_FRESH) &&
           mm2_backend_configured(d);
}

static bool fence_complete_locked(mm2_device *d, bool fresh)
{
    if (d->life_bad || d->fault || d->posted != d->processed || !mm2_backend_configured(d))
        return false;
    if (!fresh) return d->state == MM2_BOOT && d->initial_mount;
    return d->state == MM2_WAIT_FRESH && d->restore.idle_j_seen &&
           d->mounts == 1 && d->applied > 0 &&
           d->queued == d->applied && d->applied_at_mount == d->applied &&
           d->on_order && d->on_order < d->queue_order &&
           d->queue_order < d->apply_order && d->apply_order < d->mount_order;
}

static void bind_if_ready(mm2_device *d)
{
    uint32_t lock = mm2_backend_lock();
    const bool fresh = d->state == MM2_WAIT_FRESH;
    if (!fence_complete_locked(d, fresh)) {
        mm2_backend_unlock(lock);
        return;
    }
    if (fresh && mm2_backend_midi_pending(d)) {
        /* New class already has MIDI before app admission. The paced fixture
           permits none; do not dispatch this or label it useful fresh RX. */
        lifecycle_bad_locked(d, MM2_F_IO);
        mm2_backend_unlock(lock);
        return;
    }
    if (d->generation == UINT32_MAX) {
        lifecycle_bad_locked(d, MM2_F_LIMIT);
        mm2_backend_unlock(lock);
        return;
    }
    ++d->generation;
    mm2_backend_unlock(lock);
    void *const ctx = d->links.io.ctx;
    if (!d->links.io.attach(ctx, handle(d, MM1_MUSIC_TX))) {
        mm2_fail_lifecycle(d, MM2_F_LINK);
        return;
    }
    if (!d->links.io.attach(ctx, handle(d, MM1_MUSIC_RX))) {
        mm2_fail_lifecycle(d, MM2_F_LINK);
        detach_one(d, MM1_MUSIC_TX);
        return;
    }

    lock = mm2_backend_lock();
    d->bound = true;
    if (!fence_complete_locked(d, fresh)) {
        lifecycle_bad_locked(d, MM2_F_EDGE);
        mm2_backend_unlock(lock);
        retire_bindings(d);
        return;
    }
    if (fresh) d->admit_order = order_locked(d);
    d->state = fresh ? MM2_REBINDING : MM2_LIVE_OLD;
    const bool usable = !d->life_bad;
    mm2_backend_unlock(lock);
    if (!fresh || !usable) return;

    d->links.rebound(ctx, d->generation);
    lock = mm2_backend_lock();
    if (d->life_bad || d->fault || d->posted != d->processed || !mm2_backend_configured(d) ||
        mm2_backend_midi_pending(d)) {
        lifecycle_bad_locked(d, MM2_F_EDGE);
    } else {
        d->state = MM2_LIVE_FRESH;
    }
    mm2_backend_unlock(lock);
}

static void cut_now(mm2_device *d)
{
    /* Gate before calling cut; neither another packet nor CDC may dispatch. */
    uint32_t lock = mm2_backend_lock();
    if (d->state != MM2_LIVE_OLD || !d->armed || !mm2_online_locked(d) || d->fault) {
        lifecycle_bad_locked(d, MM2_F_EDGE);
        mm2_backend_unlock(lock);
        return;
    }
    d->state = MM2_CUT_REQUEST;
    mm2_backend_unlock(lock);
    d->links.cut(d->links.io.ctx);
    lock = mm2_backend_lock();
    const bool off = !d->life_bad && d->posted == d->processed &&
                     mm2_backend_pullup(d, false);
    if (off) {
        d->off_us = mm2_backend_now(d);
        d->state = MM2_PULLUP_OFF;
        struct mm2_restore_record *const r = &d->restore;
        r->original_gen = d->generation;
        r->off_us = r->last_off_tick_us = d->off_us;
        r->off_posted = d->posted;
        r->off_processed = d->processed;
        r->off_ordinal = restore_order(d);
        r->owed = 1; /* independent of any outcome of the callbacks below */
    } else {
        lifecycle_bad_locked(d, MM2_F_EDGE);
    }
    mm2_backend_unlock(lock);
    if (!off) return;
    retire_bindings(d);
    if (d->cdc_discard) fail_at(d, MM2_F_IO, MM2_R_DIRTY_APP);
    /* Copy the same owner evidence used by READ, not private Router state. */
    mm2_local *const s = &d->local_copy;
    memset(s, 0, sizeof(*s));
    d->links.snapshot(d->links.io.ctx, s);
    lock = mm2_backend_lock();
    d->restore.saved_us = s->saved_us;
    d->restore.controller_fault = s->sticky_fault;
    d->restore.controller_staged = s->staged;
    d->restore.controller_cancelled = s->cancelled;
    d->restore.controller_mask = s->x_mask;
    d->restore.controller_rows = s->nrow;
    if (s->sticky_fault || s->token != d->restore.token || s->old_gen != d->generation)
        lifecycle_bad_locked(d, MM2_F_CONTROLLER);
    mm2_backend_unlock(lock);
}

enum { MM2_R_PENDING = MM2_R_RESET | MM2_R_SETUP | MM2_R_QUEUE |
                       MM2_R_IRQ | MM2_R_BUFFER };

static void record_idle_j_locked(mm2_device *d, struct mm2_bus_sample sample, uint64_t now)
{
    if (d->life_bad || d->fault || d->restore.idle_j_seen) return;
    if ((sample.flags & MM2_R_PENDING) || !(sample.flags & MM2_R_UP) ||
        d->posted != d->processed || d->posted != d->restore.after_posted) {
        d->restore.boundary_bad = 1;
        fail_at_locked(d, MM2_F_EDGE, MM2_R_POST_SET);
        return;
    }
    /* A clean post-SET line sample before the first eligible reset enqueue.
       Neither a sampled J nor the later IRQ dates the electrical SE0 onset. */
    if (sample.flags & MM2_R_J) {
        d->restore.idle_j_seen = 1;
        d->restore.j_us = now;
    }
}

static void restore_locked(mm2_device *d, uint64_t now, bool reversed)
{
    struct mm2_restore_record *const r = &d->restore;
    r->owed = 0; /* consume before backend call, including failure */
    r->attempts = 1;
    r->attempt_ordinal = restore_order(d);
    r->attempt_us = now;
    if (reversed) fail_at_locked(d, MM2_F_TIMEOUT, MM2_R_CLOCK);
    else if (now - d->off_us > OFF_MAX_US) fail_at_locked(d, MM2_F_TIMEOUT, MM2_R_LATE);

    r->before = mm2_backend_sample(d);
    r->before_posted = d->posted;
    r->before_processed = d->processed;
    if ((r->before.flags & (MM2_R_UP | MM2_R_PENDING)) ||
        d->posted == UINT32_MAX || d->posted != d->processed || d->posted != r->off_posted ||
        d->processed != r->off_processed) {
        r->boundary_bad = 1;
        fail_at_locked(d, MM2_F_EDGE, MM2_R_PRE_SET);
    }

    r->set_returned = mm2_backend_pullup(d, true) ? 1u : 0u;
    r->after = mm2_backend_sample(d);
    r->after_posted = d->posted;
    r->after_processed = d->processed;
    r->returned_us = mm2_backend_now(d);
    r->returned_ordinal = restore_order(d);
    r->readback = (r->after.flags & MM2_R_UP) ? 1u : 0u;
    if ((r->after.flags & MM2_R_PENDING) || r->after_posted != r->before_posted ||
        r->after_processed != r->before_processed || r->after_posted != r->after_processed) {
        r->boundary_bad = 1;
        fail_at_locked(d, MM2_F_EDGE, MM2_R_POST_SET);
    }
    if (!r->set_returned || !r->readback) {
        fail_at_locked(d, MM2_F_EDGE, r->set_returned ? MM2_R_READBACK : MM2_R_SET_FAILED);
        return; /* never retry; no confirmed software ON record */
    }

    d->on_us = r->returned_us;
    d->on_order = order_locked(d);
    d->state = MM2_WAIT_FRESH;
    if (r->returned_us < now || r->returned_us < d->off_us ||
        reversed || r->returned_us - d->off_us < OFF_MIN_US) {
        fail_at_locked(d, MM2_F_TIMEOUT, MM2_R_CLOCK);
    } else if (r->returned_us - d->off_us > OFF_MAX_US) {
        fail_at_locked(d, MM2_F_TIMEOUT, MM2_R_LATE);
    } else {
        r->timing_ok = 1;
    }
    record_idle_j_locked(d, r->after, r->returned_us);
}

static void run_timer(mm2_device *d)
{
    const uint32_t lock = mm2_backend_lock();
    if (d->restore.owed) {
        const uint64_t now = mm2_backend_now(d);
        const bool reversed = now < d->restore.last_off_tick_us;
        d->restore.last_off_tick_us = now;
        if (reversed || now - d->off_us >= OFF_MIN_US)
            restore_locked(d, now, reversed);
    } else if (!d->life_bad && !d->fault && d->state == MM2_WAIT_FRESH) {
        const uint64_t now = mm2_backend_now(d);
        if (now < d->on_us || now - d->on_us > RECONFIG_TIMEOUT_US) {
            fail_at_locked(d, MM2_F_TIMEOUT, MM2_R_NO_CONFIG);
        } else if (!d->restore.idle_j_seen) {
            record_idle_j_locked(d, mm2_backend_sample(d), now);
        }
    }
    mm2_backend_unlock(lock);
}

static bool valid_data(mm1_note n)
{
    return n.key <= 127 && n.velocity <= 127;
}

static bool decode(const uint8_t p[4], mm1_note *out)
{
    mm1_note n = {p[1], p[2], p[3]};
    const uint8_t kind = n.status >> 4;
    if ((kind != 8 && kind != 9) || p[0] != kind || !valid_data(n))
        return false;
    if (kind == 9 && n.velocity == 0) n.status ^= 0x10;
    *out = n;
    return true;
}

mm1_send mm2_device_send(mm2_device *d, mm1_handle dst, mm1_note n)
{
    const uint8_t kind = n.status >> 4;
    mm1_send result;
    if (!valid_data(n) || (kind != 8 && (kind != 9 || n.velocity == 0))) {
        result = MM1_INVALID;
    } else {
        const uint32_t lock = mm2_backend_lock();
        if (d->fault || !mm2_online_locked(d) || dst.id.board != MM1_BASE ||
            dst.id.port != MM1_MUSIC_TX || dst.gen != d->generation) {
            result = MM1_OFFLINE;
        } else {
            const uint8_t packet[4] = {kind, n.status, n.key, n.velocity};
            result = mm2_backend_send_midi(d, packet) ? MM1_ACCEPTED : MM1_FULL;
        }
        mm2_backend_unlock(lock);
    }
    if (result == MM1_ACCEPTED) mm2_add(d, &d->music_tx, 1);
    else mm2_fail(d, MM2_F_IO);
    return result;
}

void mm2_device_service(mm2_device *d)
{
    if (!d->ready) return;
    mm2_backend_pump(d);
    uint32_t lock = mm2_backend_lock();
    const bool lost = d->lost;
    mm2_backend_unlock(lock);
    if (lost) retire_bindings(d);
    run_timer(d);
    bind_if_ready(d);

    for (unsigned i = 0; i < MIDI_BUDGET; ++i) {
        uint8_t p[4];
        lock = mm2_backend_lock();
        const bool got = !d->fault && mm2_online_locked(d) && mm2_backend_read_midi(d, p);
        const uint64_t at = got ? mm2_backend_now(d) : 0;
        mm2_backend_unlock(lock);
        if (!got) break;
        mm1_note note;
        if (!decode(p, &note)) {
            mm2_fail(d, MM2_F_IO);
            break;
        }
        mm2_add(d, &d->music_rx, 1);
        if (d->fault) break;
        void *const ctx = d->links.io.ctx;
        const mm1_flow result = d->links.io.ingest(ctx,
            (mm1_event){handle(d, MM1_MUSIC_RX), at, note});
        const bool cut = d->links.cut_pending(ctx);
        if (result != MM1_OK) mm2_fail(d, MM2_F_IO);
        if (cut) {
            cut_now(d);
            return;
        }
    }
    mm2_cdc_service(d);
}
