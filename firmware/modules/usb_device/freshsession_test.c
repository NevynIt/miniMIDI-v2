/* T134 - USB Device fresh-session lifecycle regression (host fake backend).
 *
 * Scope: the Device owner only, across a modeled boot reset/reinit. The model is
 * what a boot does to a statically allocated owner: the instance storage is
 * zeroed and mm1_device_init() is called again. It is a host model, not a
 * production path, and it claims nothing about a physical reset, a USB
 * controller, host-side reconnect, or Boot1 acceptance.
 *
 * Exercised here:
 *   - a handle from the retired session is refused with OFFLINE by
 *     mm1_device_send(), both before and after the fresh configure;
 *   - no session-A queue content, partial CDC line or reply byte survives the
 *     reinit, and no unsolicited status appears;
 *   - a reinit emits no detach edges: retire-TX-then-RX belongs to the proven
 *     loss path exercised above, not to a reinit;
 *   - the fresh session admits MIDI RX, MIDI TX and one CDC status query with
 *     counters restarted for the new owner instance.
 *
 * Documented limit, pinned but not endorsed: generation is a per-owner-instance
 * counter that restarts at the first configure of each boot, so a handle carried
 * across a reinit whose value equals the fresh generation is indistinguishable
 * at this fence. Peers must not carry handles across a reinit. The check below
 * records current behaviour so that a change becomes visible.
 */
#include "mm1_device_instance.h"
#include "slice1_fake.h"

#include <stdio.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #expr); return false; \
} } while (0)

struct fixture {
    mm1_device dev;
    mm1_handle tx;
    unsigned edges_len, events_len, reads;
    struct { char kind; mm1_handle h; } edges[16];
    mm1_event events[8];
};

static void edge(struct fixture *f, char kind, mm1_handle h)
{
    if (f->edges_len < sizeof(f->edges) / sizeof(*f->edges)) {
        const unsigned i = f->edges_len++;
        f->edges[i].kind = kind;
        f->edges[i].h = h;
    }
}

static bool attach(void *ctx, mm1_handle h)
{
    struct fixture *f = ctx;
    edge(f, 'A', h);
    if (h.id.port == MM1_MUSIC_TX) f->tx = h;
    return true;
}

static mm1_flow detach_link(void *ctx, mm1_handle h)
{
    edge(ctx, 'D', h);
    return MM1_OK;
}

static mm1_flow ingest(void *ctx, mm1_event e)
{
    struct fixture *f = ctx;
    if (f->events_len < sizeof(f->events) / sizeof(*f->events))
        f->events[f->events_len++] = e;
    return MM1_OK;
}

static mm1_state read_route(void *ctx)
{
    struct fixture *f = ctx;
    ++f->reads;
    return (mm1_state){{MM1_BASE, MM1_MAIN}, 1, 1, true};
}

static bool init(struct fixture *f)
{
    const mm1_device_links links = {f, attach, detach_link, ingest, read_route};
    return mm1_device_init(&f->dev, links);
}

static bool is_edge(const struct fixture *f, unsigned i, char kind,
                    uint16_t port, uint32_t generation)
{
    return i < f->edges_len && f->edges[i].kind == kind &&
           f->edges[i].h.id.board == MM1_BASE && f->edges[i].h.id.port == port &&
           f->edges[i].h.gen == generation;
}

static bool put_cdc(struct fixture *f, const char *s)
{
    const size_t n = strlen(s);
    return mm1_fake_put_cdc(&f->dev, (const uint8_t *)s, n) == n;
}

static bool read_status(struct fixture *f, const char *expected)
{
    uint8_t out[MM1_CDC_REPLY_BYTES + 1];
    size_t n = 0;
    for (unsigned i = 0; i < 6; ++i) {
        mm1_device_service(&f->dev);
        n += mm1_fake_take_cdc(&f->dev, out + n, sizeof(out) - n);
    }
    CHECK(strlen(expected) == MM1_CDC_REPLY_BYTES);
    CHECK(n == MM1_CDC_REPLY_BYTES);
    CHECK(memcmp(out, expected, n) == 0);
    return true;
}

static bool check_fresh_session(void)
{
    struct fixture f = {0};
    const mm1_note note = {0x90, 72, 81};
    const uint8_t on[] = {0x09, 0x90, 60, 81};
    const uint8_t off[] = {0x08, 0x82, 64, 19};
    const uint8_t echoed[] = {0x09, 0x90, 72, 81};
    const mm1_handle first_tx = {{MM1_BASE, MM1_MUSIC_TX}, 1};
    const mm1_handle stale_tx = {{MM1_BASE, MM1_MUSIC_TX}, 2};
    const mm1_handle stale_rx = {{MM1_BASE, MM1_MUSIC_RX}, 2};
    uint8_t packet[4], out[MM1_CDC_REPLY_BYTES];
    unsigned edges_after_a, events_after_a;

    /* Session A, first configuration of the first boot. */
    CHECK(init(&f));
    mm1_fake_configure(&f.dev);
    mm1_device_service(&f.dev);
    CHECK(f.edges_len == 2 && is_edge(&f, 0, 'A', MM1_MUSIC_TX, 1) &&
          is_edge(&f, 1, 'A', MM1_MUSIC_RX, 1));

    CHECK(mm1_fake_put_midi(&f.dev, on));
    mm1_device_service(&f.dev);
    CHECK(f.events_len == 1 && f.events[0].src.gen == 1 &&
          f.events[0].src.id.port == MM1_MUSIC_RX &&
          f.events[0].note.key == 60);
    CHECK(mm1_device_send(&f.dev, first_tx, note) == MM1_ACCEPTED);
    CHECK(mm1_fake_take_midi(&f.dev, packet) && memcmp(packet, echoed, 4) == 0);
    CHECK(put_cdc(&f, "Q 11111111\n"));
    CHECK(read_status(&f,
        "S 11111111 00000001 00000001 00000001 1 00000001 00000001 00000000\n"));

    /* Leave class work pending, then fence the generation on the loss path. */
    CHECK(mm1_fake_put_midi(&f.dev, off)); /* unserviced RX */
    CHECK(put_cdc(&f, "Q 22222222"));      /* partial status line, no LF */
    mm1_fake_loss(&f.dev);
    mm1_device_service(&f.dev);
    CHECK(f.edges_len == 4 && is_edge(&f, 2, 'D', MM1_MUSIC_TX, 1) &&
          is_edge(&f, 3, 'D', MM1_MUSIC_RX, 1));
    CHECK(!mm1_fake_take_midi(&f.dev, packet)); /* queued RX fenced */
    CHECK(mm1_fake_take_cdc(&f.dev, out, sizeof(out)) == 0);

    /* Second configuration of the same boot: the generation advances. */
    mm1_fake_configure(&f.dev);
    mm1_device_service(&f.dev);
    CHECK(f.edges_len == 6 && is_edge(&f, 4, 'A', MM1_MUSIC_TX, 2) &&
          is_edge(&f, 5, 'A', MM1_MUSIC_RX, 2));
    CHECK(mm1_fake_put_midi(&f.dev, on));
    mm1_device_service(&f.dev);
    CHECK(f.events_len == 2 && f.events[1].src.gen == 2);
    CHECK(mm1_device_send(&f.dev, stale_tx, note) == MM1_ACCEPTED);
    CHECK(mm1_fake_take_midi(&f.dev, packet) && memcmp(packet, echoed, 4) == 0);
    CHECK(mm1_fake_put_midi(&f.dev, off)); /* in-flight at the reset model */
    CHECK(put_cdc(&f, "Q 33333333"));      /* in-flight partial line */

    edges_after_a = f.edges_len;   /* 6 */
    events_after_a = f.events_len; /* 2 */

    /* Modeled boot reset/reinit of the Device owner. */
    CHECK(init(&f));
    mm1_device_service(&f.dev);
    CHECK(f.edges_len == edges_after_a && f.events_len == events_after_a);
    CHECK(f.reads == 1); /* the reinit produced no status snapshot */

    /* Retired-session handles are refused before any fresh configuration. */
    CHECK(mm1_device_send(&f.dev, stale_tx, note) == MM1_OFFLINE);
    CHECK(mm1_device_send(&f.dev, stale_rx, note) == MM1_OFFLINE);
    CHECK(mm1_device_send(&f.dev, first_tx, note) == MM1_OFFLINE);
    CHECK(!mm1_fake_take_midi(&f.dev, packet));
    CHECK(mm1_fake_take_cdc(&f.dev, out, sizeof(out)) == 0);
    CHECK(!mm1_fake_put_midi(&f.dev, on)); /* not configured */
    CHECK(mm1_fake_put_cdc(&f.dev, (const uint8_t *)"Q 99999999\n", 11) == 0);

    /* Fresh session admission. */
    mm1_fake_configure(&f.dev);
    mm1_device_service(&f.dev);
    CHECK(f.edges_len == edges_after_a + 2 &&
          is_edge(&f, edges_after_a, 'A', MM1_MUSIC_TX, 1) &&
          is_edge(&f, edges_after_a + 1, 'A', MM1_MUSIC_RX, 1));
    CHECK(f.tx.gen == 1 && f.tx.id.port == MM1_MUSIC_TX);

    CHECK(mm1_device_send(&f.dev, stale_tx, note) == MM1_OFFLINE);
    CHECK(mm1_device_send(&f.dev, stale_rx, note) == MM1_OFFLINE);
    CHECK(!mm1_fake_take_midi(&f.dev, packet));

    /* Documented limit: the fresh generation restarts at 1, so a carried handle
       with the same value is accepted here. Pinned to make a change visible. */
    CHECK(mm1_device_send(&f.dev, first_tx, note) == MM1_ACCEPTED);
    CHECK(mm1_fake_take_midi(&f.dev, packet) && memcmp(packet, echoed, 4) == 0);

    CHECK(mm1_fake_put_midi(&f.dev, off));
    mm1_device_service(&f.dev);
    CHECK(f.events_len == events_after_a + 1 &&
          f.events[events_after_a].src.gen == 1 &&
          f.events[events_after_a].src.id.port == MM1_MUSIC_RX &&
          f.events[events_after_a].note.status == 0x82 &&
          f.events[events_after_a].note.key == 64 &&
          f.events[events_after_a].note.velocity == 19);

    /* Counters restarted for the new owner instance: X=1 RX, T=1 TX,
       F=5 refusals (3 before configure, 2 after). */
    CHECK(put_cdc(&f, "Q 44444444\n"));
    CHECK(read_status(&f,
        "S 44444444 00000001 00000001 00000001 1 00000001 00000001 00000005\n"));
    return true;
}

int main(void)
{
    if (!check_fresh_session()) return 1;
    puts("PASS: retired generation refused and fresh MIDI/CDC session admitted "
         "after modeled boot reinit (host fake)");
    return 0;
}