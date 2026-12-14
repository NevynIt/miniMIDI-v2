/* Public-API-only Router test; no USB, Session, or test assertions in the library. */
#include "mm1_router_instance.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #expr); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static const mm1_handle a = {{MM1_BASE, MM1_MUSIC_RX}, 1};
static const mm1_handle b = {{MM1_BASE, MM1_FIXTURE_B}, 1};
static const mm1_handle tx = {{MM1_BASE, MM1_MUSIC_TX}, 1};
static const mm1_handle sink = {{MM1_BASE, MM1_FIXTURE_SINK}, 1};
static const mm1_rule ra = {
    {MM1_BASE, MM1_MAIN}, {MM1_BASE, MM1_MUSIC_RX}, {MM1_BASE, MM1_MUSIC_TX}, 12
};
static const mm1_rule rb = {
    {MM1_BASE, MM1_FIXTURE_ROUTE_B}, {MM1_BASE, MM1_FIXTURE_B},
    {MM1_BASE, MM1_FIXTURE_SINK}, 0
};

typedef struct {
    mm1_send next;
    unsigned count;
    struct {
        mm1_handle dst;
        mm1_note note;
        mm1_send result;
    } call[24];
} probe;

static mm1_send send(void *ctx, mm1_handle dst, mm1_note note)
{
    probe *p = ctx;
    CHECK(p->count < sizeof p->call / sizeof p->call[0]);
    const unsigned i = p->count++;
    const mm1_send result = p->next;
    p->call[i].dst = dst;
    p->call[i].note = note;
    p->call[i].result = result;
    p->next = MM1_ACCEPTED;
    return result;
}

static void row(const probe *p, unsigned i, mm1_handle dst, mm1_send result,
                uint8_t status, uint8_t key, uint8_t velocity)
{
    CHECK(i < p->count);
    CHECK(p->call[i].dst.id.board == dst.id.board &&
          p->call[i].dst.id.port == dst.id.port && p->call[i].dst.gen == dst.gen);
    CHECK(p->call[i].note.status == status && p->call[i].note.key == key &&
          p->call[i].note.velocity == velocity && p->call[i].result == result);
}

static mm1_flow note(mm1_router *r, mm1_handle src,
                     uint8_t status, uint8_t key, uint8_t velocity)
{
    return mm1_router_ingest(r, (mm1_event){src, 0, {status, key, velocity}});
}

static void setup(mm1_router *r, probe *p)
{
    mm1_router_init(r, (mm1_sink){p, send});
    CHECK(mm1_router_define(r, ra));
    CHECK(mm1_router_define(r, rb));
    CHECK(mm1_router_attach(r, a));
    CHECK(mm1_router_attach(r, b));
    CHECK(mm1_router_attach(r, tx));
    CHECK(mm1_router_attach(r, sink));
    CHECK(note(r, a, 0x90, 60, 80) == MM1_IGNORED);
    CHECK(mm1_router_gate(r, ra.addr, true));
    CHECK(mm1_router_gate(r, rb.addr, true));
}

static mm1_handle next_gen(mm1_handle h)
{
    ++h.gen;
    return h;
}

static void original_release(void)
{
    mm1_router r;
    probe p = {0};
    setup(&r, &p);

    /* A refused On must not reserve a lasting hold or cause a phantom Off. */
    p.next = MM1_FULL;
    CHECK(note(&r, a, 0x95, 60, 81) == MM1_REFUSED);
    CHECK(note(&r, a, 0x85, 60, 9) == MM1_IGNORED);
    CHECK(note(&r, a, 0x95, 60, 81) == MM1_OK);
    CHECK(note(&r, a, 0x95, 60, 82) == MM1_REFUSED);
    CHECK(note(&r, a, 0x95, 116, 82) == MM1_REFUSED);

    mm1_rule changed = ra;
    changed.dst = sink.id;
    changed.semitones = 7;
    CHECK(mm1_router_define(&r, changed));
    CHECK(note(&r, a, 0x95, 61, 71) == MM1_OK); /* replacement preserves gate */
    CHECK(mm1_router_gate(&r, ra.addr, false));
    CHECK(note(&r, a, 0x95, 62, 71) == MM1_IGNORED);
    CHECK(note(&r, a, 0x85, 60, 33) == MM1_OK);
    CHECK(note(&r, a, 0x85, 61, 22) == MM1_OK);
    CHECK(p.count == 5);
    row(&p, 0, tx, MM1_FULL, 0x95, 72, 81);
    row(&p, 1, tx, MM1_ACCEPTED, 0x95, 72, 81);
    row(&p, 2, sink, MM1_ACCEPTED, 0x95, 68, 71);
    row(&p, 3, tx, MM1_ACCEPTED, 0x85, 72, 33);
    row(&p, 4, sink, MM1_ACCEPTED, 0x85, 68, 22);
}

static void scoped_detach(void)
{
    mm1_router r;
    probe p = {0};
    setup(&r, &p);
    mm1_rule changed = ra;
    changed.dst = sink.id;
    CHECK(mm1_router_define(&r, changed));

    CHECK(note(&r, a, 0x90, 62, 81) == MM1_OK);
    CHECK(note(&r, b, 0x91, 65, 56) == MM1_OK);
    CHECK(note(&r, a, 0x90, 60, 80) == MM1_OK);
    changed.semitones = 7;
    CHECK(mm1_router_define(&r, changed));
    p.next = MM1_FULL;
    CHECK(mm1_router_detach(&r, a) == MM1_PENDING);
    CHECK(mm1_router_detach(&r, a) == MM1_STALE);
    CHECK(note(&r, b, 0x91, 66, 50) == MM1_REFUSED);
    CHECK(mm1_router_retry(&r) == MM1_OK);
    CHECK(mm1_router_retry(&r) == MM1_OK);
    CHECK(!mm1_router_attach(&r, a));
    CHECK(mm1_router_attach(&r, next_gen(a)));
    CHECK(!mm1_router_attach(&r, a));
    CHECK(mm1_router_detach(&r, a) == MM1_STALE);
    CHECK(note(&r, a, 0x90, 60, 90) == MM1_STALE);
    CHECK(note(&r, next_gen(a), 0x90, 60, 83) == MM1_OK);
    CHECK(note(&r, next_gen(a), 0x80, 60, 39) == MM1_OK);
    CHECK(note(&r, b, 0x81, 65, 19) == MM1_OK);
    CHECK(p.count == 9);
    row(&p, 3, sink, MM1_FULL, 0x80, 74, 0);
    row(&p, 4, sink, MM1_ACCEPTED, 0x80, 72, 0);
    row(&p, 5, sink, MM1_ACCEPTED, 0x80, 74, 0);
    row(&p, 6, sink, MM1_ACCEPTED, 0x90, 67, 83);
    row(&p, 7, sink, MM1_ACCEPTED, 0x80, 67, 39);
    row(&p, 8, sink, MM1_ACCEPTED, 0x81, 65, 19);
}

static void release_order(void)
{
    mm1_router r;
    probe p = {0};
    setup(&r, &p);
    CHECK(note(&r, a, 0x90, 60, 81) == MM1_OK);
    CHECK(note(&r, b, 0x91, 65, 56) == MM1_OK);
    p.next = MM1_FULL;
    CHECK(note(&r, b, 0x81, 65, 11) == MM1_PENDING);
    p.next = MM1_FULL;
    CHECK(note(&r, a, 0x80, 60, 22) == MM1_PENDING);
    CHECK(mm1_router_detach(&r, a) == MM1_PENDING); /* Preserve first Off velocity. */
    CHECK(p.count == 4);
    p.next = MM1_FULL;
    CHECK(mm1_router_retry(&r) == MM1_PENDING);
    CHECK(p.count == 5);
    CHECK(mm1_router_retry(&r) == MM1_PENDING);
    CHECK(p.count == 6);
    CHECK(mm1_router_retry(&r) == MM1_OK);
    CHECK(mm1_router_retry(&r) == MM1_OK);
    CHECK(p.count == 7);
    row(&p, 4, sink, MM1_FULL, 0x81, 65, 11);
    row(&p, 5, sink, MM1_ACCEPTED, 0x81, 65, 11);
    row(&p, 6, tx, MM1_ACCEPTED, 0x80, 72, 22);
}

static void destination_loss(void)
{
    mm1_router r;
    probe p = {0};
    setup(&r, &p);

    CHECK(note(&r, a, 0x90, 60, 81) == MM1_OK);
    CHECK(note(&r, a, 0x90, 61, 82) == MM1_OK);
    CHECK(note(&r, b, 0x91, 65, 56) == MM1_OK);
    p.next = MM1_FULL;
    CHECK(note(&r, a, 0x80, 60, 33) == MM1_PENDING);
    p.next = MM1_FULL;
    CHECK(note(&r, b, 0x81, 65, 19) == MM1_PENDING);
    CHECK(mm1_router_detach(&r, tx) == MM1_OK);
    CHECK(mm1_router_attach(&r, next_gen(tx)));
    CHECK(mm1_router_retry(&r) == MM1_OK);
    CHECK(note(&r, a, 0x80, 60, 33) == MM1_IGNORED);
    CHECK(note(&r, a, 0x80, 61, 33) == MM1_IGNORED);
    CHECK(p.count == 6);
    row(&p, 5, sink, MM1_ACCEPTED, 0x81, 65, 19);

    /* Inactive-at-sink, still current in Router: release is a clean retire. */
    CHECK(note(&r, a, 0x90, 60, 81) == MM1_OK);
    p.next = MM1_OFFLINE;
    CHECK(note(&r, a, 0x80, 60, 33) == MM1_OK);
    CHECK(mm1_router_retry(&r) == MM1_OK);
    CHECK(p.count == 8);
    row(&p, 7, next_gen(tx), MM1_OFFLINE, 0x80, 72, 33);

    /* Unexpected invalid release is not a permanent retry loop. */
    CHECK(note(&r, a, 0x90, 60, 81) == MM1_OK);
    p.next = MM1_INVALID;
    CHECK(note(&r, a, 0x80, 60, 33) == MM1_REFUSED);
    CHECK(mm1_router_retry(&r) == MM1_OK);
    CHECK(p.count == 10);

    /* INVALID must not displace another release that can still drain. */
    CHECK(note(&r, a, 0x90, 60, 81) == MM1_OK);
    CHECK(note(&r, b, 0x91, 65, 56) == MM1_OK);
    p.next = MM1_FULL;
    CHECK(note(&r, b, 0x81, 65, 19) == MM1_PENDING);
    p.next = MM1_INVALID;
    CHECK(note(&r, a, 0x80, 60, 33) == MM1_PENDING);
    CHECK(mm1_router_retry(&r) == MM1_OK);
    CHECK(p.count == 15);
    row(&p, 13, next_gen(tx), MM1_INVALID, 0x80, 72, 33);
    row(&p, 14, sink, MM1_ACCEPTED, 0x81, 65, 19);
}

static void bounds(void)
{
    mm1_router r;
    probe p = {0};
    setup(&r, &p);

    mm1_rule conflict = ra;
    conflict.src = b.id;
    CHECK(!mm1_router_define(&r, conflict));
    mm1_rule extra = {{MM1_BASE, 3}, tx.id, sink.id, 0};
    CHECK(!mm1_router_define(&r, extra));
    CHECK(!mm1_router_gate(&r, extra.addr, true));
    extra = ra;
    extra.semitones = -128;
    CHECK(!mm1_router_define(&r, extra));
    CHECK(!mm1_router_attach(&r, next_gen(a)));
    CHECK(note(&r, a, 0x90, 60, 0) == MM1_REFUSED);
    CHECK(note(&r, a, 0x90, 128, 80) == MM1_REFUSED);
    CHECK(note(&r, a, 0xB0, 60, 80) == MM1_REFUSED);
    CHECK(note(&r, next_gen(a), 0xB0, 128, 80) == MM1_STALE);

    for (uint8_t key = 60; key < 64; ++key)
        CHECK(note(&r, a, 0x90, key, 100) == MM1_OK);
    CHECK(note(&r, b, 0x91, 65, 80) == MM1_REFUSED);
    CHECK(p.count == 4);
    CHECK(mm1_router_detach(&r, a) == MM1_OK);
    CHECK(p.count == 8);
    for (unsigned i = 0; i < 4; ++i)
        row(&p, i + 4, tx, MM1_ACCEPTED, 0x80, (uint8_t)(72 + i), 0);

    const mm1_handle last = {a.id, UINT32_MAX};
    CHECK(mm1_router_attach(&r, last));
    CHECK(mm1_router_detach(&r, last) == MM1_OK);
    CHECK(!mm1_router_attach(&r, a));
    CHECK(!mm1_router_attach(&r, (mm1_handle){a.id, 0}));
    CHECK(!mm1_router_attach(&r, (mm1_handle){{MM1_BASE, 5}, 1}));
}

int main(void)
{
    original_release();
    scoped_detach();
    release_order();
    destination_loss();
    bounds();
    puts("mm1_midi_router: 5 isolated host cases passed");
    return EXIT_SUCCESS;
}
