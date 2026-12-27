#include "mm_comm.h"
_Static_assert(sizeof(mc_event) == 4 && sizeof(mc_packet) == 4, "short MIDI");
_Static_assert((MC_DEPTH & (MC_DEPTH - 1)) == 0, "ring mask");
static int live(const mc_link* l, mc_session s) {
    return s.id && s.generation && l->session.id == s.id && l->session.generation == s.generation;
}
void mc_reset(mc_link* l, mc_session s) {
    l->session = s;
    for (unsigned d = 0; d < 2; d++) {
        l->midi[d].cursor = (mc_cursor){0, 0};
        l->midi[d].next = 0;
        l->midi[d].rate = 0;
        l->bytes[d].cursor = (mc_cursor){0, 0};
    }
}
/* One writer per cursor. Acquire peer publication before reusing a slot.
   The owner reads its own cursor relaxed, never with a racing plain load. */
static mc_result reserve(mc_cursor* c, int put, uint32_t* i) {
    uint32_t own = __atomic_load_n(put ? &c->write : &c->read, __ATOMIC_RELAXED);
    uint32_t peer = __atomic_load_n(put ? &c->read : &c->write, __ATOMIC_ACQUIRE);
    *i = own;
    return put ? (own - peer == MC_DEPTH ? MC_BUSY : MC_OK) : (peer == own ? MC_EMPTY : MC_OK);
}
static void commit(mc_cursor* c, int put, uint32_t i) {
    __atomic_store_n(put ? &c->write : &c->read, i + 1, __ATOMIC_RELEASE);
}
static unsigned cin(fw_midi m) {
    if (m.status < 128 || m.a > 127 || m.b > 127)
        return 0;
    unsigned h = m.status >> 4;
    if ((h == 12 || h == 13) && m.b)
        return 0;
    if (h == 15 && (m.status < 248 || m.status == 249 || m.status == 253 || m.a || m.b))
        return 0;
    return h;
}
static void copy_window(mc_window* dst, const mc_window* src) {
    dst->clock.first = src->clock.first;
    dst->clock.rate = src->clock.rate;
    dst->clock.frames = src->clock.frames;
    dst->count = src->count;
    for (unsigned i = 0; i < src->count; i++)
        dst->event[i] = src->event[i];
}
mc_result mc_put_midi(mc_link* l, mc_session s, mc_direction d, const mc_window* w) {
    if (!live(l, s))
        return MC_DOWN;
    if ((unsigned)d > 1 || !w || w->count > MC_EVENTS || w->clock.frames != FW_FRAMES || !w->clock.rate ||
        w->clock.first % FW_FRAMES || w->clock.first > UINT64_MAX - FW_FRAMES)
        return MC_INVALID;
    mc_windows* q = &l->midi[d];
    if (q->rate && (q->rate != w->clock.rate || w->clock.first < q->next))
        return MC_ORDER;
    for (unsigned n = 0; n < w->count; n++)
        if (w->event[n].cable > 15 || !cin(w->event[n].data))
            return MC_INVALID;
    uint32_t i;
    if (reserve(&q->cursor, 1, &i))
        return MC_BUSY;
    copy_window(&q->slot[i % MC_DEPTH], w);
    q->rate = w->clock.rate;
    q->next = w->clock.first + FW_FRAMES;
    commit(&q->cursor, 1, i);
    return MC_OK;
}
mc_result mc_get_midi(mc_link* l, mc_session s, mc_direction d, mc_window* w) {
    if (!live(l, s))
        return MC_DOWN;
    if ((unsigned)d > 1 || !w)
        return MC_INVALID;
    mc_windows* q = &l->midi[d];
    uint32_t i;
    if (reserve(&q->cursor, 0, &i))
        return MC_EMPTY;
    copy_window(w, &q->slot[i % MC_DEPTH]);
    commit(&q->cursor, 0, i);
    return MC_OK;
}
static void copy_frame(mc_frame* dst, const mc_frame* src) {
    dst->size = src->size;
    for (unsigned i = 0; i < src->size; i++)
        dst->data[i] = src->data[i];
}
mc_result mc_put_bytes(mc_link* l, mc_session s, mc_direction d, const mc_frame* b) {
    if (!live(l, s))
        return MC_DOWN;
    if ((unsigned)d > 1 || !b || !b->size || b->size > MC_BYTES)
        return MC_INVALID;
    mc_frames* q = &l->bytes[d];
    uint32_t i;
    if (reserve(&q->cursor, 1, &i))
        return MC_BUSY;
    copy_frame(&q->slot[i % MC_DEPTH], b);
    commit(&q->cursor, 1, i);
    return MC_OK;
}
mc_result mc_get_bytes(mc_link* l, mc_session s, mc_direction d, mc_frame* b) {
    if (!live(l, s))
        return MC_DOWN;
    if ((unsigned)d > 1 || !b)
        return MC_INVALID;
    mc_frames* q = &l->bytes[d];
    uint32_t i;
    if (reserve(&q->cursor, 0, &i))
        return MC_EMPTY;
    copy_frame(b, &q->slot[i % MC_DEPTH]);
    commit(&q->cursor, 0, i);
    return MC_OK;
}
mc_result mc_usb_rx(mc_link* l, mc_session s, fw_clock clock, const mc_packet* p, uint32_t n) {
    if (!live(l, s))
        return MC_DOWN;
    if (n > MC_EVENTS || (!p && n))
        return MC_INVALID;
    mc_window w;
    w.clock.first = clock.first;
    w.clock.rate = clock.rate;
    w.clock.frames = clock.frames;
    w.count = n;
    for (unsigned i = 0; i < n; i++) {
        fw_midi m = {p[i].status, p[i].a, p[i].b};
        if (cin(m) != (p[i].header & 15))
            return MC_INVALID;
        w.event[i] = (mc_event){p[i].header >> 4, m};
    }
    return mc_put_midi(l, s, MC_RX, &w);
}
mc_result mc_usb_tx(mc_link* l, mc_session s, mc_packet* p, uint32_t cap, fw_clock* clock, uint32_t* count) {
    if (!live(l, s))
        return MC_DOWN;
    if (!clock || !count || (!p && cap))
        return MC_INVALID;
    mc_windows* q = &l->midi[MC_TX];
    uint32_t i;
    if (reserve(&q->cursor, 0, &i))
        return MC_EMPTY;
    const mc_window* w = &q->slot[i % MC_DEPTH];
    if (cap < w->count)
        return MC_BUSY;
    for (unsigned k = 0; k < w->count; k++) {
        mc_event e = w->event[k];
        fw_midi m = e.data;
        p[k] = (mc_packet){(e.cable << 4) | cin(m), m.status, m.a, m.b};
    }
    *count = w->count;
    clock->first = w->clock.first;
    clock->rate = w->clock.rate;
    clock->frames = w->clock.frames;
    commit(&q->cursor, 0, i);
    return MC_OK;
}
mc_result mc_feed(mc_link* l, mc_session s, mc_lines* a, const uint8_t* p, uint32_t n, uint32_t* used) {
    if (!used)
        return MC_INVALID;
    *used = 0;
    if (!live(l, s))
        return MC_DOWN;
    if (!a || n > MC_BYTES || (!p && n))
        return MC_INVALID;
    if (a->owner.id != s.id || a->owner.generation != s.generation) {
        a->partial.size = 0;
        a->dropping = 0;
        a->owner = s;
    }
    while (*used < n) {
        uint8_t x = p[*used];
        if (a->dropping) {
            (*used)++;
            if (x == 10)
                a->dropping = 0;
            continue;
        }
        mc_frame* b = &a->partial;
        if (x != 10 && b->size == MC_BYTES - 1) {
            b->size = 0;
            a->dropping = 1;
            (*used)++;
            return MC_OVERFLOW;
        }
        b->data[b->size++] = x;
        if (x == 10) {
            mc_result r = mc_put_bytes(l, s, MC_RX, b);
            if (r != MC_OK) {
                b->size--;
                return r;
            }
            b->size = 0;
        }
        (*used)++;
    }
    return MC_OK;
}
