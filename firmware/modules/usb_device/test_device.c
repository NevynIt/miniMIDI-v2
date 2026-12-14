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
    mm1_event events[16];
    bool reply_midi, reject_rx;
    mm1_flow flow;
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
    return h.id.port != MM1_MUSIC_RX || !f->reject_rx;
}

static mm1_flow detach(void *ctx, mm1_handle h)
{
    edge(ctx, 'D', h);
    return MM1_OK;
}

static mm1_flow ingest(void *ctx, mm1_event e)
{
    struct fixture *f = ctx;
    if (f->events_len < sizeof(f->events) / sizeof(*f->events))
        f->events[f->events_len++] = e;
    if (f->reply_midi && mm1_device_send(&f->dev, f->tx, e.note) != MM1_ACCEPTED)
        return MM1_REFUSED;
    return f->flow;
}

static mm1_state read_route(void *ctx)
{
    struct fixture *f = ctx;
    ++f->reads;
    return (mm1_state){{MM1_BASE, MM1_MAIN}, 1, 1, true};
}

static bool init(struct fixture *f)
{
    const mm1_device_links links = {f, attach, detach, ingest, read_route};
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

static bool check_framing(void)
{
    struct fixture f = {0};
    uint8_t out[MM1_CDC_REPLY_BYTES + 1], packet[4];
    const uint8_t on[] = {0x09, 0x90, 0x3c, 0x51};
    const uint8_t zero_on[] = {0x09, 0x92, 0x40, 0};
    const uint8_t normalized_off[] = {0x08, 0x82, 0x40, 0};
    const char first[] =
        "S 0123ABCD 00000001 00000001 00000001 1 00000000 00000000 00000000\n";
    CHECK(!mm1_device_init(&f.dev, (mm1_device_links){0}));
    CHECK(init(&f));
    f.reply_midi = true;
    mm1_fake_configure(&f.dev);
    mm1_device_service(&f.dev);
    mm1_fake_configure(&f.dev);
    CHECK(put_cdc(&f, "Q 0123"));
    mm1_device_service(&f.dev);
    CHECK(f.edges_len == 2 && is_edge(&f, 0, 'A', MM1_MUSIC_TX, 1) &&
          is_edge(&f, 1, 'A', MM1_MUSIC_RX, 1));
    CHECK(mm1_fake_take_cdc(&f.dev, out, sizeof(out)) == 0 && f.reads == 0);
    CHECK(put_cdc(&f, "ABCD\n"));
    mm1_device_service(&f.dev);
    CHECK(f.reads == 1);
    CHECK(mm1_fake_take_cdc(&f.dev, out, sizeof(out)) == 64);

    CHECK(mm1_fake_put_midi(&f.dev, on));
    mm1_device_service(&f.dev);
    CHECK(f.events_len == 1 && f.events[0].src.gen == 1 &&
          f.events[0].src.id.board == MM1_BASE && f.events[0].src.id.port == MM1_MUSIC_RX);
    CHECK(mm1_fake_take_midi(&f.dev, packet) && memcmp(packet, on, 4) == 0);
    CHECK(mm1_fake_take_cdc(&f.dev, out + 64, sizeof(out) - 64) == 3);
    CHECK(memcmp(out, first, sizeof(first) - 1) == 0); /* immutable despite intervening MIDI */
    CHECK(mm1_fake_put_midi(&f.dev, zero_on));
    mm1_device_service(&f.dev);
    CHECK(f.events_len == 2 && f.events[1].rx_us >= f.events[0].rx_us &&
          f.events[1].note.status == 0x82 && f.events[1].note.key == 0x40 &&
          f.events[1].note.velocity == 0);
    CHECK(mm1_fake_take_midi(&f.dev, packet) && memcmp(packet, normalized_off, 4) == 0);
    const uint8_t bad[][4] = {
        {0x19, 0x90, 0x3c, 0x51}, {0x09, 0x80, 0x3c, 0x51},
        {0x08, 0x80, 0x80, 0x51}, {0x08, 0x80, 0x3c, 0x80}
    };
    for (unsigned i = 0; i < 4; ++i) CHECK(mm1_fake_put_midi(&f.dev, bad[i]));
    mm1_device_service(&f.dev);
    CHECK(f.events_len == 2 && !mm1_fake_take_midi(&f.dev, packet));

    f.reply_midi = false;
    f.flow = MM1_IGNORED;
    for (unsigned i = 0; i < 5; ++i) CHECK(mm1_fake_put_midi(&f.dev, on));
    mm1_device_service(&f.dev);
    CHECK(f.events_len == 6);
    mm1_device_service(&f.dev);
    CHECK(f.events_len == 7);

    char oversize[71];
    memset(oversize, 'A', 69);
    memcpy(oversize, "Q 0123ABCD", 10);
    oversize[69] = '\n';
    oversize[70] = 0;
    CHECK(put_cdc(&f, oversize));
    CHECK(put_cdc(&f, "Q 0123abcd\nQ 0123ABCD\r\n"));
    mm1_device_service(&f.dev);
    mm1_device_service(&f.dev);
    CHECK(f.reads == 1 && mm1_fake_take_cdc(&f.dev, out, sizeof(out)) == 0);
    CHECK(put_cdc(&f, "Q ABCDFFFF\n"));
    CHECK(read_status(&f, "S ABCDFFFF 00000001 00000001 00000001 1 00000007 00000002 00000004\n"));
    return true;
}

static bool check_cutover(void)
{
    struct fixture f = {0};
    const mm1_note note = {0x90, 72, 81}, invalid = {0x90, 72, 0};
    const uint8_t old_input[] = {0x09, 0x90, 60, 81}, fresh[] = {0x08, 0x82, 64, 19};
    const uint8_t expected[] = {0x09, 0x90, 72, 81};
    uint8_t packet[4], out[MM1_CDC_REPLY_BYTES];
    CHECK(init(&f));
    const mm1_handle old = {{MM1_BASE, MM1_MUSIC_TX}, 1};
    CHECK(mm1_device_send(&f.dev, old, note) == MM1_OFFLINE);
    mm1_fake_configure(&f.dev);
    mm1_device_service(&f.dev);
    CHECK(mm1_device_send(&f.dev, (mm1_handle){{MM1_BASE, MM1_MUSIC_RX}, 1}, note) == MM1_OFFLINE);
    CHECK(mm1_device_send(&f.dev, old, invalid) == MM1_INVALID);
    mm1_fake_tx_block(&f.dev, true);
    CHECK(mm1_device_send(&f.dev, old, note) == MM1_FULL);
    mm1_fake_tx_block(&f.dev, false);
    mm1_device_service(&f.dev);
    CHECK(!mm1_fake_take_midi(&f.dev, packet)); /* no invisible retry */
    CHECK(mm1_device_send(&f.dev, old, note) == MM1_ACCEPTED); /* deliberately not taken */
    CHECK(put_cdc(&f, "Q 11111111\n"));
    mm1_device_service(&f.dev); /* old CDC queued prefix and retained suffix */
    CHECK(f.reads == 1);
    CHECK(mm1_fake_put_midi(&f.dev, old_input)); /* unserviced old RX */
    mm1_fake_loss(&f.dev);
    mm1_fake_configure(&f.dev);
    CHECK(mm1_device_send(&f.dev, old, note) == MM1_OFFLINE);
    CHECK(!mm1_fake_take_midi(&f.dev, packet));
    CHECK(mm1_fake_take_cdc(&f.dev, out, sizeof(out)) == 0);
    CHECK(mm1_fake_put_midi(&f.dev, fresh));
    CHECK(put_cdc(&f, "Q 22222222\n"));
    mm1_device_service(&f.dev);
    CHECK(f.edges_len == 6 && is_edge(&f, 2, 'D', MM1_MUSIC_TX, 1) &&
          is_edge(&f, 3, 'D', MM1_MUSIC_RX, 1) && is_edge(&f, 4, 'A', MM1_MUSIC_TX, 2) &&
          is_edge(&f, 5, 'A', MM1_MUSIC_RX, 2));
    CHECK(f.events_len == 1 && f.events[0].src.gen == 2 && f.events[0].note.key == 64);
    CHECK(mm1_device_send(&f.dev, old, note) == MM1_OFFLINE);
    CHECK(!mm1_fake_take_midi(&f.dev, packet));
    CHECK(read_status(&f, "S 22222222 00000002 00000001 00000001 1 00000001 00000001 00000005\n"));
    CHECK(mm1_device_send(&f.dev, f.tx, note) == MM1_ACCEPTED);
    CHECK(mm1_fake_take_midi(&f.dev, packet) && memcmp(packet, expected, 4) == 0);

    CHECK(put_cdc(&f, "Q 33333333")); /* missing LF at retirement */
    mm1_device_service(&f.dev);
    CHECK(f.reads == 2);
    mm1_fake_loss(&f.dev);
    mm1_fake_configure(&f.dev);
    CHECK(put_cdc(&f, "\n"));
    mm1_device_service(&f.dev);
    CHECK(f.reads == 2 && mm1_fake_take_cdc(&f.dev, out, sizeof(out)) == 0);
    CHECK(put_cdc(&f, "Q 44444444\n"));
    CHECK(read_status(&f, "S 44444444 00000003 00000001 00000001 1 00000001 00000002 00000006\n"));
    return true;
}

static bool check_failed_attach(void)
{
    struct fixture f = {0};
    const uint8_t on[] = {0x09, 0x90, 0x3c, 0x51};
    CHECK(init(&f));
    f.reject_rx = true;
    mm1_fake_configure(&f.dev);
    CHECK(mm1_fake_put_midi(&f.dev, on));
    CHECK(put_cdc(&f, "Q 11111111\n"));
    mm1_device_service(&f.dev);
    CHECK(f.edges_len == 3 && is_edge(&f, 0, 'A', MM1_MUSIC_TX, 1) &&
          is_edge(&f, 1, 'A', MM1_MUSIC_RX, 1) && is_edge(&f, 2, 'D', MM1_MUSIC_TX, 1));
    CHECK(f.events_len == 0 && f.reads == 0);
    f.reject_rx = false;
    mm1_fake_configure(&f.dev);
    mm1_device_service(&f.dev);
    CHECK(f.edges_len == 3 && f.events_len == 0);
    mm1_fake_loss(&f.dev);
    mm1_fake_configure(&f.dev);
    CHECK(mm1_fake_put_midi(&f.dev, on));
    f.flow = MM1_REFUSED;
    CHECK(put_cdc(&f, "Q 22222222\n"));
    CHECK(read_status(&f, "S 22222222 00000002 00000001 00000001 1 00000001 00000000 00000002\n"));
    CHECK(f.events_len == 1 && f.events[0].src.gen == 2 && f.reads == 1);
    return true;
}

int main(void)
{
    if (!check_framing() || !check_cutover() || !check_failed_attach()) return 1;
    puts("PASS: packet framing, bounded CDC, and Device generation fences (host fake)");
    return 0;
}
