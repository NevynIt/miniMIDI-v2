#include "link.h"
#if FW_FRAMES != 32 || FRAME_CLOCK_VERSION != 1 || MM_MEMORY_VERSION != 1
#error "E06 requires 32-frame v1 providers"
#endif
// Big-endian bytes down a slot, 16 slots per frame.
enum { HEADER = 0, PCM = 2, NOTES = 10, BANK = 12 };
static unsigned pos(unsigned slot, unsigned byte) { return 32 * (byte / 2) + 2 * slot + byte % 2; }
static void put(e06_wire *w, unsigned s, unsigned i, unsigned n, uint64_t v) {
    while (n) {
        w->bytes[pos(s, i + --n)] = (uint8_t)v;
        v >>= 8;
    }
}
static uint64_t get(const e06_wire *w, unsigned s, unsigned i, unsigned n) {
    uint64_t v = 0;
    while (n--)
        v = (v << 8) | w->bytes[pos(s, i++)];
    return v;
}
static bool valid(const frame_tick *t) {
    return t && t->block.rate == 48000 && t->block.frames == 32 && !(t->block.first % 32) &&
           t->block.first <= UINT64_MAX - 32;
}
static bool message(fw_midi m) {
    return m.status >= 128 && m.status < 240 && m.a < 128 && m.b < 128 &&
           (!(m.status >= 192 && m.status < 224) || !m.b);
}
bool e06_encode(e06_wire *w, const frame_tick *t, uint8_t ch, unsigned lead, const int16_t *p,
                const e06_control *c) {
    if (!w || !valid(t) || lead > 3 || !p || !c || c->count > 4 ||
        t->block.first / 32 > UINT64_MAX / 32 - 1 - lead)
        return false;
    for (unsigned i = 0; i < c->count; i++)
        if (!message(c->midi[i]))
            return false;
    for (unsigned i = 0; i < sizeof w->bytes; i++)
        w->bytes[i] = 0;
    put(w, HEADER, 0, 2, 0xe601);
    put(w, HEADER, 2, 1, ch);
    put(w, HEADER, 3, 1, lead);
    put(w, HEADER, 4, 8, t->epoch);
    put(w, HEADER, 12, 8, t->block.first / 32);
    for (unsigned i = 0; i < 32; i++)
        put(w, PCM, 2 * i, 2, (uint16_t)p[i]);
    put(w, NOTES, 0, 1, c->count);
    for (unsigned i = 0; i < c->count; i++) {
        fw_midi m = c->midi[i];
        put(w, NOTES, 1 + 3 * i, 3, ((unsigned)m.status << 16) | (m.a << 8) | m.b);
    }
    put(w, BANK, 0, 4, c->version);
    for (unsigned i = 0; i < 2; i++)
        put(w, BANK, 4 + 4 * i, 4, c->values[i]);
    return true;
}
bool e06_init(e06_rx *r, mm_track *p, uint8_t ch, unsigned lead) {
    if (!r || !p || lead > 3 || p->future < lead)
        return false;
    *r = (e06_rx){.pcm = p, .channel = ch, .lead = lead};
    return true;
}
bool e06_begin(e06_rx *r, const frame_tick *t) {
    if (!r || !valid(t))
        return false;
    uint64_t b = t->block.first / 32;
    if (r->active && (r->epoch != t->epoch || b <= r->now))
        return false;
    if (!mm_advance(r->pcm, b))
        return false;
    r->epoch = t->epoch;
    r->now = b;
    r->active = true;
    r->closed = false;
    return true;
}
e06_status e06_receive(e06_rx *r, const e06_wire *w) {
    if (!r || !r->active || !w || get(w, HEADER, 0, 2) != 0xe601 || get(w, HEADER, 2, 1) != r->channel ||
        get(w, HEADER, 3, 1) != r->lead || get(w, HEADER, 4, 8) != r->epoch)
        return E06_BAD;
    uint64_t src = get(w, HEADER, 12, 8);
    if (src > UINT64_MAX / 32 - 1 - r->lead)
        return E06_BAD;
    uint64_t target = src + r->lead;
    if (target < r->now || (target == r->now && r->closed))
        return E06_LATE;
    if (target - r->now > r->pcm->future || target - r->now > 3)
        return E06_EARLY;
    e06_cell *cell = &r->pending[target % 4];
    if (cell->valid && cell->target == target)
        return E06_DUP;
    e06_control c = {0};
    c.count = get(w, NOTES, 0, 1);
    if (c.count > 4)
        return E06_BAD;
    for (unsigned i = 0; i < c.count; i++) {
        uint32_t v = get(w, NOTES, 1 + i * 3, 3);
        c.midi[i] = (fw_midi){v >> 16, v >> 8, v};
        if (!message(c.midi[i]))
            return E06_BAD;
    }
    c.version = get(w, BANK, 0, 4);
    for (unsigned i = 0; i < 2; i++)
        c.values[i] = get(w, BANK, 4 + i * 4, 4);
    mm_write wr = {0};
    if (!mm_writer(r->pcm, &wr))
        return E06_BUSY;
    int16_t *p = mm_output(&wr, (int)(target - r->now));
    for (unsigned i = 0; i < 32; i++)
        p[i] = (int)get(w, PCM, i * 2, 2) - 65536 * (int)(get(w, PCM, i * 2, 1) >> 7);
    mm_publish(&wr);
    *cell = (e06_cell){c, target, true};
    return E06_OK;
}
e06_status e06_take(e06_rx *r, int16_t *p, e06_control *c) {
    if (!r || !r->active || r->closed || !p || !c)
        return E06_BAD;
    e06_cell *cell = &r->pending[r->now % 4];
    if (!cell->valid || cell->target != r->now) {
        for (unsigned i = 0; i < 32; i++)
            p[i] = 0;
        *c = (e06_control){0};
        r->closed = true;
        return E06_GAP;
    }
    mm_read rd = {0};
    if (!mm_reader(r->pcm, &rd))
        return E06_BUSY;
    const int16_t *in = mm_input(&rd, 0);
    for (unsigned i = 0; i < 32; i++)
        p[i] = in[i];
    mm_release(&rd);
    *c = cell->control;
    r->closed = true;
    return E06_OK;
}
