/* T136 focused Router held-note reset regression.
   Public API only (slice1.h): no USB, Session, or Runtime Boot integration,
   and no physical reconnect claim. Scenario: leave a note held through the
   +12 transpose route, reset the Router instance through mm1_router_init,
   then require the same channel/key On to be transformed and emitted again
   and the matched Off to be emitted. A build whose init leaks the
   note-release ledger across reset must fail here. */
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
static const mm1_handle tx = {{MM1_BASE, MM1_MUSIC_TX}, 1};
static const mm1_rule ra = {
    {MM1_BASE, MM1_MAIN}, {MM1_BASE, MM1_MUSIC_RX}, {MM1_BASE, MM1_MUSIC_TX}, 12
};

typedef struct {
    mm1_send next;
    unsigned count;
    struct {
        mm1_handle dst;
        mm1_note note;
        mm1_send result;
    } call[8];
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

/* (Re)establish the +12 transpose route through the public contract. */
static void bind(mm1_router *r, probe *p)
{
    mm1_router_init(r, (mm1_sink){p, send});
    CHECK(mm1_router_define(r, ra));
    CHECK(mm1_router_gate(r, ra.addr, true));
    CHECK(mm1_router_attach(r, a));
    CHECK(mm1_router_attach(r, tx));
}

static void held_note_reset(void)
{
    /* Zeroed so a leaking init has defined state to leak from. */
    mm1_router r = {0};
    probe p = {0};
    bind(&r, &p);

    /* Leave a note held through the +12 route: On is transformed and emitted. */
    CHECK(note(&r, a, 0x90, 60, 80) == MM1_OK);
    CHECK(p.count == 1);
    row(&p, 0, tx, MM1_ACCEPTED, 0x90, 72, 80);
    /* The hold is live: a duplicate On for the same key is refused. */
    CHECK(note(&r, a, 0x90, 60, 81) == MM1_REFUSED);
    CHECK(p.count == 1);

    /* Fresh Router instance: re-init must clear the note-release ledger. */
    bind(&r, &p);

    /* Same channel/key On is transformed and emitted again. */
    CHECK(note(&r, a, 0x90, 60, 80) == MM1_OK);
    CHECK(p.count == 2);
    row(&p, 1, tx, MM1_ACCEPTED, 0x90, 72, 80);

    /* Matched Off is emitted against the transformed key. */
    CHECK(note(&r, a, 0x80, 60, 40) == MM1_OK);
    CHECK(p.count == 3);
    row(&p, 2, tx, MM1_ACCEPTED, 0x80, 72, 40);

    /* The fresh instance tracks its own holds normally. */
    CHECK(note(&r, a, 0x90, 60, 82) == MM1_OK);
    CHECK(p.count == 4);
    row(&p, 3, tx, MM1_ACCEPTED, 0x90, 72, 82);
    CHECK(note(&r, a, 0x90, 60, 83) == MM1_REFUSED);
    CHECK(note(&r, a, 0x80, 60, 41) == MM1_OK);
    CHECK(p.count == 5);
    row(&p, 4, tx, MM1_ACCEPTED, 0x80, 72, 41);
}

int main(void)
{
    held_note_reset();
    puts("mm1_midi_router: held-note reset regression passed");
    return EXIT_SUCCESS;
}
