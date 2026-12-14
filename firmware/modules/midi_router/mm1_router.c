#include "mm1_router_instance.h"

static bool valid_port(mm1_port id)
{
    return id.board == MM1_BASE && id.port >= MM1_MUSIC_RX &&
           id.port <= MM1_FIXTURE_SINK;
}

static bool same_port(mm1_port a, mm1_port b)
{
    return a.board == b.board && a.port == b.port;
}

static bool same_handle(mm1_handle a, mm1_handle b)
{
    return same_port(a.id, b.id) && a.gen == b.gen;
}

static bool same_addr(mm1_addr a, mm1_addr b)
{
    return a.node == b.node && a.route == b.route;
}

static bool current(const mm1_router *r, mm1_handle h)
{
    if (!valid_port(h.id) || !h.gen)
        return false;
    const mm1_router_binding *b = &r->ports[h.id.port - MM1_MUSIC_RX];
    return b->live && b->gen == h.gen;
}

static bool valid_note(mm1_note n)
{
    const unsigned kind = n.status & 0xF0u;
    return n.key <= 127 && n.velocity <= 127 &&
           (kind == 0x80u || (kind == 0x90u && n.velocity != 0));
}

void mm1_router_init(mm1_router *r, mm1_sink sink)
{
    *r = (mm1_router){.sink = sink};
}

bool mm1_router_define(mm1_router *r, mm1_rule rule)
{
    if (rule.addr.node != MM1_BASE || !rule.addr.route ||
        !valid_port(rule.src) || !valid_port(rule.dst) ||
        same_port(rule.src, rule.dst) || rule.semitones < -127)
        return false;

    unsigned slot = r->row_count;
    for (unsigned i = 0; i < r->row_count; ++i) {
        const mm1_rule *old = &r->rows[i].rule;
        if (same_addr(old->addr, rule.addr))
            slot = i;
        else if (same_port(old->src, rule.src))
            return false;
    }
    if (slot == r->row_count) {
        if (slot == MM1_ROUTER_RULE_CAPACITY)
            return false;
        r->rows[slot].enabled = false;
        ++r->row_count;
    }
    r->rows[slot].rule = rule;
    return true;
}

bool mm1_router_gate(mm1_router *r, mm1_addr addr, bool enabled)
{
    for (unsigned i = 0; i < r->row_count; ++i) {
        if (same_addr(r->rows[i].rule.addr, addr)) {
            r->rows[i].enabled = enabled;
            return true;
        }
    }
    return false;
}

bool mm1_router_attach(mm1_router *r, mm1_handle h)
{
    if (!valid_port(h.id))
        return false;

    mm1_router_binding *b = &r->ports[h.id.port - MM1_MUSIC_RX];
    if (b->live || h.gen <= b->gen)
        return false;
    *b = (mm1_router_binding){.gen = h.gen, .live = true};
    return true;
}

static void erase_hold(mm1_router *r, unsigned i)
{
    --r->hold_count;
    for (; i < r->hold_count; ++i)
        r->holds[i] = r->holds[i + 1];
}

static bool has_pending(const mm1_router *r)
{
    return r->hold_count && r->holds[r->hold_count - 1].pending;
}

static mm1_send deliver(mm1_router *r, mm1_handle dst, mm1_note note)
{
    if (!current(r, dst) || !r->sink.send)
        return MM1_OFFLINE;
    return r->sink.send(r->sink.ctx, dst, note);
}

/* First release: a full sink moves the exact Off to the pending tail.
   The caller cannot replay this operation. */
static mm1_flow release(mm1_router *r, unsigned i, uint8_t velocity)
{
    mm1_router_hold hold = r->holds[i];
    hold.off.velocity = velocity;
    mm1_send result = deliver(r, hold.dst, hold.off);
    erase_hold(r, i);
    if (result == MM1_FULL) {
        hold.pending = true;
        r->holds[r->hold_count++] = hold;
        return MM1_PENDING;
    }
    return result == MM1_ACCEPTED || result == MM1_OFFLINE ? MM1_OK : MM1_REFUSED;
}

mm1_flow mm1_router_detach(mm1_router *r, mm1_handle h)
{
    if (!current(r, h))
        return MM1_STALE;
    r->ports[h.id.port - MM1_MUSIC_RX].live = false;

    bool pending = false;
    bool fault = false;
    unsigned i = 0;
    /* Visit each original entry once, even when FULL appends a pending Off. */
    for (unsigned left = r->hold_count; left; --left) {
        const mm1_router_hold *hold = &r->holds[i];
        if (same_handle(hold->dst, h)) {
            erase_hold(r, i);
        } else if (same_handle(hold->src, h)) {
            if (hold->pending) {
                pending = true;
                ++i;
            } else {
                mm1_flow flow = release(r, i, 0);
                pending |= flow == MM1_PENDING;
                fault |= flow == MM1_REFUSED;
            }
        } else {
            ++i;
        }
    }
    if (pending || (fault && has_pending(r)))
        return MM1_PENDING;
    return fault ? MM1_REFUSED : MM1_OK;
}

static const mm1_rule *enabled_rule(const mm1_router *r, mm1_port src)
{
    for (unsigned i = 0; i < r->row_count; ++i) {
        const mm1_router_row *row = &r->rows[i];
        if (row->enabled && same_port(row->rule.src, src))
            return &row->rule;
    }
    return 0;
}

static unsigned held_key(const mm1_router *r, mm1_event e)
{
    for (unsigned i = 0; i < r->hold_count; ++i) {
        const mm1_router_hold *h = &r->holds[i];
        if (same_handle(h->src, e.src) && h->input_key == e.note.key &&
            ((h->off.status ^ e.note.status) & 0x0Fu) == 0)
            return i;
    }
    return r->hold_count;
}

mm1_flow mm1_router_ingest(mm1_router *r, mm1_event e)
{
    if (!current(r, e.src))
        return MM1_STALE;
    if (!valid_note(e.note))
        return MM1_REFUSED;

    const unsigned held = held_key(r, e);
    if ((e.note.status & 0xF0u) == 0x80u) {
        if (held == r->hold_count)
            return MM1_IGNORED;
        if (r->holds[held].pending)
            return MM1_PENDING;
        mm1_flow result = release(r, held, e.note.velocity);
        return result == MM1_REFUSED && has_pending(r) ? MM1_PENDING : result;
    }

    const mm1_rule *rule = enabled_rule(r, e.src.id);
    if (!rule)
        return MM1_IGNORED;
    const int key = (int)e.note.key + rule->semitones;
    if (key < 0 || key > 127 || held != r->hold_count ||
        r->hold_count == MM1_ROUTER_HOLD_CAPACITY || has_pending(r))
        return MM1_REFUSED;

    /* With synchronous, single-context calls this free slot is reserved
       across the sink call, but isn't a hold until the sink accepts. */
    const mm1_handle dst = {rule->dst, r->ports[rule->dst.port - MM1_MUSIC_RX].gen};
    mm1_note note = e.note;
    note.key = (uint8_t)key;
    if (deliver(r, dst, note) != MM1_ACCEPTED)
        return MM1_REFUSED;
    r->holds[r->hold_count++] = (mm1_router_hold){
        .src = e.src, .dst = dst, .input_key = e.note.key,
        .off = {(uint8_t)(0x80u | (note.status & 0x0Fu)), note.key, 0}
    };
    return MM1_OK;
}

mm1_flow mm1_router_retry(mm1_router *r)
{
    for (unsigned i = 0; i < r->hold_count; ++i) {
        const mm1_router_hold *hold = &r->holds[i];
        if (!hold->pending)
            continue;
        mm1_send result = deliver(r, hold->dst, hold->off);
        if (result == MM1_FULL)
            return MM1_PENDING;
        erase_hold(r, i);
        if (has_pending(r))
            return MM1_PENDING;
        return result == MM1_ACCEPTED || result == MM1_OFFLINE ? MM1_OK : MM1_REFUSED;
    }
    return MM1_OK;
}
