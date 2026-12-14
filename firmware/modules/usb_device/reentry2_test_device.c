#include "mm2_device_instance.h"
#include "mm2_diag_fake.h"

#include <stdio.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #expr); return false; \
} } while (0)

enum { HEADER = 164, ONE_ROW = HEADER + 24 };
enum { W_TAG = 1, W_TOKEN_LO = 2, W_TOKEN_HI = 3, W_PHASE = 6, W_GEN = 7,
       W_ARM_GEN = 8, W_RX = 12, W_TX = 14, W_FAULT = 15, W_STAGED = 17,
       W_CANCELLED = 18, W_OFF_LO = 26, W_ON_LO = 28, W_QUEUED = 30,
       W_APPLIED = 31, W_MOUNTS = 32, W_AT_MOUNT = 33, W_ON_ORDER = 34,
       W_QUEUE_ORDER = 35, W_APPLY_ORDER = 36, W_MOUNT_ORDER = 37,
       W_ADMIT_ORDER = 38, W_CDC_DISCARD = 39, W_NROW = 40 };

static const char arm_request[] = "A 12345678ABCDEF01\n";
static const uint8_t marker[] = {0x09, 0x9f, 50, 19};
static const uint8_t ordinary[] = {0x09, 0x90, 60, 55};

struct fixture {
    mm2_device dev;
    mm2_local local;
    mm1_handle tx;
    unsigned arms, cuts, rebounds, ingests, edge_count, reads;
    struct { char op; mm1_handle h; } edges[12];
    bool ask_cut, refuse_arm, echo;
};

static void edge(struct fixture *f, char op, mm1_handle h)
{
    if (f->edge_count < sizeof(f->edges) / sizeof(*f->edges)) {
        const unsigned n = f->edge_count++;
        f->edges[n].op = op;
        f->edges[n].h = h;
    }
}

static bool attach(void *ctx, mm1_handle h)
{
    struct fixture *f = ctx;
    edge(f, 'A', h);
    if (h.id.port == MM1_MUSIC_TX) f->tx = h;
    return true;
}

static mm1_flow detach(void *ctx, mm1_handle h)
{
    edge(ctx, 'D', h);
    return MM1_OK;
}

static mm1_flow ingest(void *ctx, mm1_event e)
{
    struct fixture *f = ctx;
    ++f->ingests;
    if (e.note.status == 0x9f && e.note.key == 50 && e.note.velocity == 19) {
        f->local.saved_us = e.rx_us;
        f->local.staged = 1;
        f->ask_cut = true;
        return MM1_OK;
    }
    if (f->echo && mm2_device_send(&f->dev, f->tx, e.note) != MM1_ACCEPTED)
        return MM1_REFUSED;
    ++f->local.wire_router_calls;
    return MM1_OK;
}

static mm1_state route(void *ctx)
{
    struct fixture *f = ctx;
    ++f->reads;
    return (mm1_state){{MM1_BASE, MM1_MAIN}, 1, 1, true};
}

static bool arm(void *ctx, uint64_t token, uint32_t gen)
{
    struct fixture *f = ctx;
    ++f->arms;
    if (f->refuse_arm) return false;
    f->local.token = token;
    f->local.old_gen = gen;
    f->local.phase = MM2_P_ARMED;
    f->local.nrow = 1;
    f->local.rows[0] = (mm2_row){{MM2_X_OK, 3, 1, 4, 1, 0x914138}};
    return true;
}

static bool cut_pending(void *ctx)
{
    return ((struct fixture *)ctx)->ask_cut;
}

static void cut(void *ctx)
{
    struct fixture *f = ctx;
    ++f->cuts;
    f->ask_cut = false;
    f->local.phase = MM2_P_CUT;
    f->local.cancelled = 1;
}

static void rebound(void *ctx, uint32_t g)
{
    struct fixture *f = ctx;
    ++f->rebounds;
    if (g != f->local.old_gen + 1) f->local.sticky_fault = 1;
    f->local.phase = MM2_P_REBOUND;
    f->local.replay_us = f->local.saved_us;
}

static void snapshot(void *ctx, mm2_local *out) { *out = ((struct fixture *)ctx)->local; }
static void tick(struct fixture *f) { mm2_device_service(&f->dev); }

static bool start(struct fixture *f)
{
    CHECK(mm2_device_init(&f->dev, (mm2_links){{f, attach, detach, ingest, route},
          arm, cut_pending, cut, rebound, snapshot}));
    mm2_fake_advance_us(&f->dev, 1000000);
    mm2_fake_configure(&f->dev);
    tick(f);
    CHECK(f->edge_count == 2);
    return true;
}

static bool put(struct fixture *f, const char *s)
{
    const size_t n = strlen(s);
    return mm2_fake_put_cdc(&f->dev, (const uint8_t *)s, n) == n;
}

static size_t collect(struct fixture *f, uint8_t *p, size_t cap)
{
    size_t n = 0;
    for (unsigned i = 0; i < 96 && n < cap; ++i) {
        tick(f);
        const size_t room = cap - n;
        n += mm2_fake_take_cdc(&f->dev, p + n, room < 13 ? room : 13);
    }
    return n;
}

static bool response(struct fixture *f, const char *expected)
{
    uint8_t bytes[64];
    const size_t n = collect(f, bytes, sizeof(bytes));
    CHECK(n == strlen(expected) && memcmp(bytes, expected, n) == 0);
    return true;
}

static uint32_t word(const uint8_t *p, unsigned w)
{
    p += w * 4;
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static bool arm_good(struct fixture *f)
{
    CHECK(put(f, arm_request));
    CHECK(response(f, "K 12345678ABCDEF01\n"));
    CHECK(f->arms == 1);
    return true;
}

static bool framing(void)
{
    struct fixture f = {0};
    uint8_t p[MM2_REPLY_BYTES + 1];
    CHECK(start(&f));
    CHECK(put(&f, "R 0123"));
    tick(&f);
    CHECK(f.reads == 0 && mm2_fake_take_cdc(&f.dev, p, sizeof(p)) == 0);
    CHECK(put(&f, "ABCD\n"));
    tick(&f);
    CHECK(f.reads == 1);
    CHECK(mm2_fake_take_cdc(&f.dev, p, sizeof(p)) == 32);
    /* Change live data before the immutable suffix is sent. */
    f.local.sticky_fault = 16;
    CHECK(32 + collect(&f, p + 32, sizeof(p) - 32) == HEADER);
    CHECK(memcmp(p, "R2S1", 4) == 0 && word(p, W_TAG) == 0x0123abcd &&
          word(p, W_PHASE) == MM2_P_IDLE && word(p, W_GEN) == 1 &&
          word(p, W_FAULT) == 0 && word(p, W_NROW) == 0);
    CHECK(put(&f, "R 11110000\n"));
    CHECK(collect(&f, p, sizeof(p)) == HEADER);
    CHECK(word(p, W_TAG) == 0x11110000 && word(p, W_PHASE) == MM2_P_FAIL &&
          word(p, W_FAULT) == 16);
    CHECK(put(&f, "R 22220000\n"));
    CHECK(collect(&f, p, sizeof(p)) == HEADER);
    CHECK(word(p, W_FAULT) == 16 && word(p, W_PHASE) == MM2_P_FAIL);

    struct fixture g = {0};
    CHECK(start(&g));
    CHECK(put(&g, "R 0123abcd\n") && response(&g, "N 01\n"));
    CHECK(put(&g, "R 0123ABCD\r\n") && response(&g, "N 01\n"));
    CHECK(put(&g, "A 0000000000000000\n") && response(&g, "N 01\n"));
    char long_line[87];
    memset(long_line, 'A', sizeof(long_line));
    memcpy(long_line, "A 12345678ABCDEF01", 18);
    long_line[85] = '\n';
    long_line[86] = '\0';
    CHECK(put(&g, long_line));
    tick(&g);
    CHECK(g.arms == 0 && mm2_fake_take_cdc(&g.dev, p, sizeof(p)) == 0);
    CHECK(response(&g, "N 01\n"));
    CHECK(put(&g, "A 12345678"));
    tick(&g);
    CHECK(g.arms == 0 && mm2_fake_take_cdc(&g.dev, p, sizeof(p)) == 0);
    CHECK(put(&g, "ABCDEF01\n") && response(&g, "K 12345678ABCDEF01\n"));
    CHECK(put(&g, arm_request) && response(&g, "N 02\n"));
    CHECK(put(&g, "A DEADBEEF12345678\n") && response(&g, "N 02\n"));
    CHECK(put(&g, "R A1A2A3A4\n"));
    CHECK(collect(&g, p, sizeof(p)) == ONE_ROW);
    CHECK(g.arms == 1 && word(p, W_TOKEN_LO) == 0xabcdef01 &&
          word(p, W_TOKEN_HI) == 0x12345678 && word(p, W_ARM_GEN) == 1 &&
          word(p, W_NROW) == 1 && word(p, 41) == MM2_X_OK &&
          word(p, 46) == 0x914138 && word(p, W_FAULT) == 0);

    struct fixture h = {0};
    CHECK(start(&h));
    h.refuse_arm = true;
    CHECK(put(&h, arm_request) && response(&h, "N 03\n"));
    CHECK(put(&h, arm_request) && response(&h, "N 02\n"));
    CHECK(put(&h, "R 44440000\n"));
    CHECK(collect(&h, p, sizeof(p)) == HEADER);
    CHECK(h.arms == 1 && word(p, W_PHASE) == MM2_P_FAIL && word(p, W_FAULT));
    return true;
}

static bool is_edge(const struct fixture *f, unsigned i, char op, uint16_t port, uint32_t gen)
{
    return i < f->edge_count && f->edges[i].op == op &&
           f->edges[i].h.id.board == MM1_BASE && f->edges[i].h.id.port == port &&
           f->edges[i].h.gen == gen;
}

static bool fire_cut(struct fixture *f)
{
    CHECK(mm2_fake_put_midi(&f->dev, marker));
    CHECK(mm2_fake_put_midi(&f->dev, ordinary)); /* pending, must not dispatch */
    tick(f);
    CHECK(f->ingests == 1 && f->cuts == 1 && f->rebounds == 0);
    CHECK(f->edge_count == 4 && is_edge(f, 2, 'D', MM1_MUSIC_TX, 1) &&
          is_edge(f, 3, 'D', MM1_MUSIC_RX, 1));
    CHECK(!mm2_fake_put_midi(&f->dev, ordinary));
    return true;
}

static void restore_pullup(struct fixture *f)
{
    mm2_fake_advance_us(&f->dev, 1000000);
    tick(f);
}

static bool cutover(bool separate_ticks)
{
    struct fixture f = {0};
    uint8_t p[MM2_REPLY_BYTES + 1], note[4];
    CHECK(start(&f) && arm_good(&f));
    if (separate_ticks) {
        CHECK(put(&f, "R AABC"));
        tick(&f); /* six bytes in the application parser */
    } else {
        const mm1_note unobserved = {0x90, 51, 22};
        CHECK(mm2_device_send(&f.dev, f.tx, unobserved) == MM1_ACCEPTED);
        CHECK(put(&f, "R 99990000\n"));
        tick(&f); /* 32 accepted, unread; 156 still in app reply slot */
    }

    CHECK(fire_cut(&f));
    mm2_fake_advance_us(&f.dev, 999999);
    tick(&f);
    CHECK(f.edge_count == 4 && !mm2_fake_put_midi(&f.dev, ordinary));
    mm2_fake_advance_us(&f.dev, 1);
    tick(&f);
    CHECK(f.edge_count == 4 && f.rebounds == 0);

    mm2_fake_reset_queued(&f.dev);
    if (separate_ticks) {
        tick(&f);
        CHECK(f.edge_count == 4 && f.rebounds == 0);
    } else {
        mm2_fake_reset_queued(&f.dev); /* two legitimate resets, one reattach */
    }
    mm2_fake_reset_processed(&f.dev);
    if (separate_ticks) {
        tick(&f);
        CHECK(f.edge_count == 4 && f.rebounds == 0);
    } else {
        mm2_fake_reset_processed(&f.dev);
    }
    mm2_fake_configure(&f.dev);
    tick(&f);
    CHECK(f.edge_count == 6 && is_edge(&f, 4, 'A', MM1_MUSIC_TX, 2) &&
          is_edge(&f, 5, 'A', MM1_MUSIC_RX, 2) && f.rebounds == 1 && f.ingests == 1);
    CHECK(!mm2_fake_take_midi(&f.dev, note) && mm2_fake_take_cdc(&f.dev, p, sizeof(p)) == 0);
    if (separate_ticks) CHECK(put(&f, "DEEF\n") && response(&f, "N 01\n"));

    CHECK(put(&f, "R 55550000\n"));
    CHECK(collect(&f, p, sizeof(p)) == ONE_ROW);
    CHECK(word(p, W_TAG) == 0x55550000 && word(p, W_PHASE) == MM2_P_REBOUND &&
          word(p, W_GEN) == 2 && word(p, W_ARM_GEN) == 1 && word(p, W_FAULT) == 0 &&
          word(p, W_RX) == 1 && word(p, W_TX) == (separate_ticks ? 0u : 1u) &&
          word(p, W_STAGED) == 1 && word(p, W_CANCELLED) == 1);
    CHECK(word(p, W_OFF_LO) == 1000000 && word(p, W_ON_LO) == 2000000 &&
          word(p, W_QUEUED) == (separate_ticks ? 1u : 2u) &&
          word(p, W_APPLIED) == word(p, W_QUEUED) &&
          word(p, W_MOUNTS) == 1 && word(p, W_AT_MOUNT) == word(p, W_APPLIED));
    CHECK(word(p, W_ON_ORDER) && word(p, W_ON_ORDER) < word(p, W_QUEUE_ORDER) &&
          word(p, W_QUEUE_ORDER) < word(p, W_APPLY_ORDER) &&
          word(p, W_APPLY_ORDER) < word(p, W_MOUNT_ORDER) &&
          word(p, W_MOUNT_ORDER) < word(p, W_ADMIT_ORDER));
    CHECK(word(p, W_CDC_DISCARD) == (separate_ticks ? 6u : ONE_ROW - 32u));

    f.echo = true;
    CHECK(mm2_fake_put_midi(&f.dev, ordinary));
    tick(&f);
    CHECK(f.ingests == 2 && mm2_fake_take_midi(&f.dev, note) &&
          memcmp(note, ordinary, sizeof(note)) == 0 && !mm2_fake_take_midi(&f.dev, note));
    const mm1_handle stale = {{MM1_BASE, MM1_MUSIC_TX}, 1};
    CHECK(mm2_device_send(&f.dev, stale, (mm1_note){0x90, 60, 55}) == MM1_OFFLINE);
    CHECK(!mm2_fake_take_midi(&f.dev, note));
    CHECK(put(&f, "R 56660000\n"));
    CHECK(collect(&f, p, sizeof(p)) == ONE_ROW);
    CHECK(word(p, W_PHASE) == MM2_P_FAIL && word(p, W_FAULT));
    return true;
}

static bool negative_edges(void)
{
    static const char *const scripts[] = {"", "Q", "QA", "M", "QM", "A",
                                          "AQM", "QMA", "QAMQ", "QAMM"};
    uint8_t p[MM2_REPLY_BYTES + 1];
    for (unsigned i = 0; i < sizeof(scripts) / sizeof(*scripts); ++i) {
        struct fixture f = {0};
        CHECK(start(&f) && arm_good(&f) && fire_cut(&f));
        restore_pullup(&f);
        for (const char *s = scripts[i]; *s; ++s) {
            if (*s == 'Q') mm2_fake_reset_queued(&f.dev);
            else if (*s == 'A') mm2_fake_reset_processed(&f.dev);
            else mm2_fake_configure(&f.dev);
        }
        tick(&f);
        CHECK(f.edge_count == 4 && f.rebounds == 0 && f.ingests == 1);
        (void)put(&f, "R 1A2B3C4D\n");
        CHECK(collect(&f, p, sizeof(p)) == 0);
    }

    struct fixture before_on = {0};
    CHECK(start(&before_on) && arm_good(&before_on) && fire_cut(&before_on));
    mm2_fake_reset_queued(&before_on.dev);
    mm2_fake_reset_processed(&before_on.dev);
    restore_pullup(&before_on);
    mm2_fake_configure(&before_on.dev);
    tick(&before_on);
    CHECK(before_on.edge_count == 4 && before_on.rebounds == 0);

    struct fixture fenced_midi = {0};
    CHECK(start(&fenced_midi) && arm_good(&fenced_midi) && fire_cut(&fenced_midi));
    restore_pullup(&fenced_midi);
    mm2_fake_reset_queued(&fenced_midi.dev);
    mm2_fake_reset_processed(&fenced_midi.dev);
    mm2_fake_configure(&fenced_midi.dev);
    CHECK(mm2_fake_put_midi(&fenced_midi.dev, ordinary));
    tick(&fenced_midi);
    CHECK(fenced_midi.edge_count == 4 && fenced_midi.rebounds == 0 && fenced_midi.ingests == 1);

    struct fixture wrap = {0};
    CHECK(start(&wrap) && arm_good(&wrap) && fire_cut(&wrap));
    wrap.dev.generation = UINT32_MAX; /* isolated white-box bound, no fake public override */
    restore_pullup(&wrap);
    mm2_fake_reset_queued(&wrap.dev);
    mm2_fake_reset_processed(&wrap.dev);
    mm2_fake_configure(&wrap.dev);
    tick(&wrap);
    CHECK(wrap.edge_count == 4 && wrap.rebounds == 0 && wrap.dev.generation == UINT32_MAX);
    return true;
}

int main(void)
{
    if (!framing() || !cutover(false) || !cutover(true) || !negative_edges()) return 1;
    puts("PASS: Reentry 2 Device framing, cut, epoch fence and raced-edge negatives (host fake)");
    return 0;
}
