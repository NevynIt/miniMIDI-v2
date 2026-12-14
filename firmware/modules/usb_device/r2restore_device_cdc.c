#include "device_backend.h"

#include <string.h>

enum { CDC_RX_BUDGET = 64, CDC_TX_BUDGET = 64, HEADER_WORDS = 41 };

void mm2_cdc_discard(mm2_device *d)
{
    mm2_add(d, &d->cdc_discard, d->request_bytes);
    mm2_add(d, &d->cdc_discard, (uint32_t)(d->reply_len - d->reply_pos));
    d->request_len = d->reply_len = d->reply_pos = 0;
    d->request_bytes = 0;
    d->overlong = false;
}

static void make_error(mm2_device *d, uint8_t code)
{
    const uint8_t n[] = {'N', ' ', '0', code, '\n'};
    memcpy(d->reply, n, sizeof(n));
    d->reply_pos = 0;
    d->reply_len = sizeof(n);
}

static void make_ack(mm2_device *d, uint64_t token)
{
    static const char digits[] = "0123456789ABCDEF";
    d->reply[0] = 'K';
    d->reply[1] = ' ';
    for (unsigned i = 0; i < 16; ++i)
        d->reply[2 + i] = (uint8_t)digits[(token >> ((15 - i) * 4)) & 15u];
    d->reply[18] = '\n';
    d->reply_pos = 0;
    d->reply_len = MM2_REQUEST_BYTES;
}

static uint8_t *put32(uint8_t *p, uint32_t v)
{
    for (unsigned i = 0; i < 4; ++i)
        *p++ = (uint8_t)(v >> (i * 8));
    return p;
}

#define HALVES(v) (uint32_t)(v), (uint32_t)((v) >> 32)

static void make_snapshot(mm2_device *d, uint32_t challenge)
{
    mm2_local *const s = &d->local_copy;
    memset(s, 0, sizeof(*s));
    d->links.snapshot(d->links.io.ctx, s);
    const mm1_state route = d->links.io.read_route(d->links.io.ctx);
    uint32_t snapshot_fault = s->sticky_fault;
    if (s->nrow > MM2_ROWS) {
        s->nrow = MM2_ROWS;
        snapshot_fault |= MM2_F_LIMIT;
    }
    if (route.addr.node != MM1_BASE || route.addr.route != MM1_MAIN ||
        (s->phase > MM2_P_DONE && (s->phase != MM2_P_FAIL || !s->sticky_fault)))
        snapshot_fault |= MM2_F_CONTROLLER;
    const uint32_t lock = mm2_backend_lock();
    /* The owners latch their own health independently of READ. */
    snapshot_fault |= d->fault;
    const uint64_t at = mm2_backend_now(d);
    const uint32_t words[HEADER_WORDS] = {
        UINT32_C(0x31533252), challenge, HALVES(s->token), HALVES(at),
        snapshot_fault ? MM2_P_FAIL : s->phase, d->generation, s->old_gen,
        route.intent, route.rev, route.enabled ? 1u : 0u,
        d->music_rx, s->wire_router_calls, d->music_tx, snapshot_fault, s->x_mask,
        s->staged, s->cancelled, s->injected, s->slot_full, s->stale_sink_calls,
        HALVES(s->saved_us), HALVES(s->replay_us), HALVES(d->off_us), HALVES(d->on_us),
        d->queued, d->applied, d->mounts, d->applied_at_mount, d->on_order,
        d->queue_order, d->apply_order, d->mount_order, d->admit_order,
        d->cdc_discard, s->nrow
    };
    mm2_backend_unlock(lock);
    uint8_t *p = d->reply;
    for (unsigned i = 0; i < HEADER_WORDS; ++i) p = put32(p, words[i]);
    for (uint32_t i = 0; i < s->nrow; ++i) {
        for (unsigned j = 0; j < 6; ++j) p = put32(p, s->rows[i].w[j]);
    }
    d->reply_pos = 0;
    d->reply_len = (uint16_t)(p - d->reply);
}

#undef HALVES

static bool decode_hex(const uint8_t *p, unsigned n, uint64_t *out)
{
    uint64_t value = 0;
    for (unsigned i = 0; i < n; ++i) {
        uint8_t byte = p[i], digit;
        if (byte >= '0' && byte <= '9') digit = (uint8_t)(byte - '0');
        else if (byte >= 'A' && byte <= 'F') digit = (uint8_t)(byte - 'A' + 10);
        else return false;
        value = (value << 4) | digit;
    }
    *out = value;
    return true;
}

static void arm(mm2_device *d, uint64_t token)
{
    if (!token) {
        make_error(d, '1');
        return;
    }
    const uint32_t lock = mm2_backend_lock();
    const bool live = mm2_online_locked(d) && d->state == MM2_LIVE_OLD && !d->fault;
    mm2_backend_unlock(lock);
    if (!live || d->armed || d->music_rx || d->music_tx || d->cdc_discard) {
        make_error(d, '2');
        return;
    }
    mm2_local *const s = &d->local_copy;
    memset(s, 0, sizeof(*s));
    d->links.snapshot(d->links.io.ctx, s);
    if (s->sticky_fault || s->phase != MM2_P_IDLE || s->token || s->nrow ||
        s->old_gen || s->wire_router_calls || s->x_mask || s->staged ||
        s->cancelled || s->injected || s->slot_full || s->stale_sink_calls ||
        s->saved_us || s->replay_us) {
        make_error(d, '2');
        return;
    }
    d->armed = true;
    if (!d->links.arm(d->links.io.ctx, token, d->generation)) {
        mm2_fail(d, MM2_F_CONTROLLER);
        make_error(d, '3');
    } else {
        /* Retain the ARM identity before any later cut callback can stop. */
        d->restore.token = token;
        d->restore.original_gen = d->generation;
        make_ack(d, token);
    }
}

static void process_line(mm2_device *d)
{
    const uint8_t n = d->request_len;
    const uint8_t *const req = d->request;
    const bool overlong = d->overlong;
    d->request_len = 0;
    d->request_bytes = 0;
    d->overlong = false;
    uint64_t value;
    if (!overlong && n >= 2 && req[1] == ' ') {
        if (req[0] == 'A' && n == 18 && decode_hex(req + 2, 16, &value)) {
            arm(d, value);
            return;
        }
        if (req[0] == 'R' && n == 10 && decode_hex(req + 2, 8, &value)) {
            make_snapshot(d, (uint32_t)value);
            return;
        }
    }
    make_error(d, '1');
}

static void flush_reply(mm2_device *d)
{
    size_t room = d->reply_len - d->reply_pos;
    if (room > CDC_TX_BUDGET) room = CDC_TX_BUDGET;
    const uint32_t lock = mm2_backend_lock();
    const size_t written = mm2_online_locked(d) ?
        mm2_backend_write_cdc(d, d->reply + d->reply_pos, room) : 0;
    mm2_backend_unlock(lock);
    d->reply_pos = (uint16_t)(d->reply_pos + written);
    if (d->reply_pos == d->reply_len) d->reply_pos = d->reply_len = 0;
}

void mm2_cdc_service(mm2_device *d)
{
    if (d->reply_len) {
        flush_reply(d);
        return;
    }
    for (unsigned i = 0; i < CDC_RX_BUDGET; ++i) {
        uint8_t byte;
        const uint32_t lock = mm2_backend_lock();
        const bool got = mm2_online_locked(d) && mm2_backend_read_cdc(d, &byte);
        mm2_backend_unlock(lock);
        if (!got) break;
        if (byte == '\n') {
            process_line(d);
            flush_reply(d);
            break;
        }
        mm2_add(d, &d->request_bytes, 1);
        if (d->request_len == sizeof(d->request)) d->overlong = true;
        else d->request[d->request_len++] = byte;
    }
}
