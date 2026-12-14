#include "device_backend.h"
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
    bool ask_cut, refuse_arm, echo, refuse_detach;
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
    struct fixture *const f = ctx;
    edge(f, 'D', h);
    return f->refuse_detach ? MM1_REFUSED : MM1_OK;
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
        /* Leave bytes in the OLD class queue, not the app parser. */
    } else {
        const mm1_note unobserved = {0x90, 51, 22};
        CHECK(mm2_device_send(&f.dev, f.tx, unobserved) == MM1_ACCEPTED);
        CHECK(put(&f, "R 99990000\n"));
        /* Finish writes to the fake class queue without draining host IN.
           Positive reentry owns no partial application reply at cut. */
        for (unsigned i = 0; i < 8; ++i) tick(&f);
    }

    CHECK(fire_cut(&f));
    mm2_fake_advance_us(&f.dev, 999999);
    tick(&f);
    CHECK(f.edge_count == 4 && f.dev.restore.owed && !f.dev.fake.set_calls &&
          !mm2_fake_put_midi(&f.dev, ordinary));
    mm2_fake_advance_us(&f.dev, 1);
    tick(&f);
    CHECK(f.edge_count == 4 && f.rebounds == 0 && !f.dev.restore.owed &&
          f.dev.fake.set_calls == 1 && f.dev.restore.timing_ok &&
          f.dev.restore.idle_j_seen && !f.dev.restore.boundary_bad);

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
    CHECK(word(p, W_CDC_DISCARD) == 0);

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
    CHECK(before_on.edge_count == 4 && before_on.rebounds == 0 &&
          before_on.dev.fake.set_calls == 1 && before_on.dev.on_us &&
          before_on.dev.restore.first_reason == MM2_R_OFF_QUEUE &&
          before_on.dev.restore.off_posted == before_on.dev.restore.off_processed &&
          before_on.dev.restore.before_posted == before_on.dev.restore.before_processed &&
          before_on.dev.restore.before_posted == before_on.dev.restore.off_posted + 1 &&
          !before_on.dev.queued && !before_on.dev.applied);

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

static void fresh_attempt(struct fixture *f)
{
    mm2_fake_reset_queued(&f->dev);
    mm2_fake_reset_processed(&f->dev);
    mm2_fake_configure(&f->dev);
    tick(f);
}

static bool refused_fresh(struct fixture *f)
{
    uint8_t bytes[MM2_REPLY_BYTES + 1], p[4];
    fresh_attempt(f);
    CHECK(f->dev.generation == 1 && !f->dev.admit_order && !f->rebounds &&
          f->edge_count == 4 && f->ingests == 1 && f->cuts == 1);
    /* If the mock class is physically present, application services stay
       RAM-only. Neither an ARM nor a READ can dispatch in the failed cut. */
    (void)put(f, "R 1A2B3C4D\nA DEADBEEF12345678\n");
    (void)mm2_fake_put_midi(&f->dev, ordinary);
    CHECK(collect(f, bytes, sizeof(bytes)) == 0);
    CHECK(f->arms == 1 && f->ingests == 1 && !mm2_fake_take_midi(&f->dev, p));
    CHECK(mm2_device_send(&f->dev, f->tx, (mm1_note){0x90, 60, 55}) == MM1_OFFLINE);
    CHECK(f->dev.fake.set_calls == 1 && f->dev.restore.attempts == 1 &&
          !f->dev.restore.owed);
    return true;
}

static bool check_timing(void)
{
    static const uint32_t due[] = {1000000, 1500000, 1500001};
    for (unsigned i = 0; i < sizeof(due) / sizeof(*due); ++i) {
        struct fixture f = {0};
        CHECK(start(&f) && arm_good(&f) && fire_cut(&f));
        CHECK(f.dev.restore.owed && f.dev.restore.original_gen == 1 &&
              f.dev.restore.token == UINT64_C(0x12345678abcdef01) &&
              f.dev.restore.controller_staged == 1 &&
              f.dev.restore.controller_cancelled == 1);
        mm2_fake_advance_us(&f.dev, 999999);
        tick(&f);
        CHECK(!f.dev.fake.set_calls && f.dev.restore.owed);
        mm2_fake_advance_us(&f.dev, due[i] - 999999);
        tick(&f);
        const struct mm2_restore_record *const r = &f.dev.restore;
        CHECK(f.dev.fake.set_calls == 1 && r->attempts == 1 && !r->owed &&
              r->set_returned && r->readback && r->returned_us == r->attempt_us &&
              r->attempt_us - r->off_us == due[i] && f.dev.on_us == r->returned_us &&
              r->off_ordinal < r->attempt_ordinal && r->attempt_ordinal < r->returned_ordinal);
        if (i < 2) {
            CHECK(r->timing_ok && !f.dev.fault && r->idle_j_seen);
            fresh_attempt(&f);
            CHECK(f.rebounds == 1 && f.dev.generation == 2 && f.dev.fake.set_calls == 1);
        } else {
            CHECK(!r->timing_ok && r->first_reason == MM2_R_LATE && f.dev.life_bad);
            CHECK(refused_fresh(&f));
        }
    }

    struct fixture f = {0};
    CHECK(start(&f) && arm_good(&f) && fire_cut(&f));
    mm2_fake_advance_us(&f.dev, 300000);
    tick(&f);
    CHECK(!f.dev.fake.set_calls);
    --f.dev.fake.now; /* regress while still above off_us */
    tick(&f);
    CHECK(f.dev.restore.first_reason == MM2_R_CLOCK && !f.dev.restore.timing_ok &&
          f.dev.fake.set_calls == 1 && f.dev.on_us);
    CHECK(refused_fresh(&f));
    return true;
}

static bool check_restore_faults(void)
{
    for (unsigned kind = 0; kind < 10; ++kind) {
        struct fixture f = {0};
        CHECK(start(&f) && arm_good(&f));
        if (kind == 2) f.refuse_detach = true;
        if (kind == 8) {
            CHECK(put(&f, "R AABC"));
            tick(&f); /* six old bytes in parser: explicitly disqualify */
        }
        if (kind == 9) {
            CHECK(put(&f, "R 12345678\n"));
            tick(&f); /* 32-byte prefix queued; old app suffix remains */
        }
        CHECK(fire_cut(&f));
        if (kind == 0) {
            mm2_fake_reset_queued(&f.dev);
            mm2_fake_reset_processed(&f.dev); /* paired, both OFF: still fatal */
        } else if (kind == 1) {
            mm2_fake_reset_queued(&f.dev); /* undrained at SET */
        } else if (kind == 3) {
            f.dev.fake.pre_flags = MM2_R_RESET; /* latched but not yet enqueued */
        } else if (kind == 4) {
            f.dev.fake.post_flags = MM2_R_SETUP; /* first seen across SET */
        } else if (kind == 5) {
            f.dev.fake.pre_flags = MM2_R_SETUP;
        } else if (kind == 6) {
            f.dev.fake.fail_set = true;
        } else if (kind == 7) {
            f.dev.fake.false_readback = true;
        }
        restore_pullup(&f);
        const struct mm2_restore_record *const r = &f.dev.restore;
        CHECK(f.dev.fake.set_calls == 1 && r->attempts == 1 && !r->owed &&
              f.dev.life_bad && r->first_fault && !r->idle_j_seen);
        if (kind < 2) {
            CHECK(r->first_reason == MM2_R_OFF_QUEUE && r->boundary_bad && f.dev.on_us);
            CHECK((r->before_posted == r->before_processed) == (kind == 0));
        } else if (kind == 2) {
            CHECK(r->first_reason == MM2_R_DETACH && r->first_fault == MM2_F_LINK && f.dev.on_us);
        } else if (kind < 6) {
            CHECK(r->boundary_bad && f.dev.on_us &&
                  r->first_reason == (kind == 4 ? MM2_R_POST_SET : MM2_R_PRE_SET));
            CHECK(r->before_posted == r->before_processed &&
                  r->after_posted == r->after_processed);
            if (kind == 4 || kind == 5) {
                /* Model a stale SETUP's worst-case configure callback
                   before BUS_RESET in the same DCD dispatch order. */
                mm2_fake_configure(&f.dev);
            }
        } else if (kind < 8) {
            CHECK(!f.dev.on_us && !f.dev.on_order && !r->readback &&
                  r->set_returned == (kind == 7 ? 1u : 0u) &&
                  r->first_reason == (kind == 7 ? MM2_R_READBACK : MM2_R_SET_FAILED));
        } else {
            CHECK(r->first_reason == MM2_R_DIRTY_APP && f.dev.cdc_discard != 0 && f.dev.on_us);
        }
        CHECK(refused_fresh(&f));
    }

    struct fixture no_off = {0};
    CHECK(start(&no_off) && arm_good(&no_off));
    no_off.dev.fake.pullup = false; /* backend refuses CLR; no debt */
    CHECK(mm2_fake_put_midi(&no_off.dev, marker));
    tick(&no_off);
    restore_pullup(&no_off);
    CHECK(no_off.cuts == 1 && no_off.edge_count == 2 && no_off.dev.life_bad &&
          !no_off.dev.restore.owed && !no_off.dev.restore.attempts && !no_off.dev.fake.set_calls);
    return true;
}

static bool check_idle_and_loss(void)
{
    struct fixture f = {0};
    CHECK(start(&f) && arm_good(&f) && fire_cut(&f));
    f.dev.fake.suppress_j = true;
    restore_pullup(&f);
    CHECK(f.dev.on_us && !f.dev.restore.idle_j_seen && !f.dev.fault);
    CHECK(refused_fresh(&f)); /* no observed clean J, no eligible reset */
    CHECK(f.dev.restore.first_reason == MM2_R_UNQUALIFIED_QUEUE);

    struct fixture loss = {0};
    CHECK(start(&loss) && arm_good(&loss) && fire_cut(&loss));
    restore_pullup(&loss);
    mm2_edge_loss(&loss.dev); /* isolated model of a native loss callback */
    CHECK(refused_fresh(&loss) && loss.dev.restore.first_reason == MM2_R_UMOUNT);

    struct fixture late = {0};
    uint8_t p[MM2_REPLY_BYTES + 1];
    CHECK(start(&late) && arm_good(&late) && fire_cut(&late));
    restore_pullup(&late);
    fresh_attempt(&late);
    CHECK(late.rebounds == 1 && late.dev.generation == 2 && late.edge_count == 6);
    mm2_fake_reset_queued(&late.dev);
    mm2_fake_reset_processed(&late.dev);
    mm2_fake_configure(&late.dev);
    tick(&late);
    CHECK(late.dev.life_bad && late.dev.generation == 2 && late.rebounds == 1 &&
          late.edge_count == 8 && late.dev.restore.attempts == 1 && late.dev.fake.set_calls == 1);
    (void)put(&late, "R 11110000\n");
    CHECK(collect(&late, p, sizeof(p)) == 0);
    return true;
}

int main(void)
{
    if (!framing() || !cutover(false) || !cutover(true) || !negative_edges() ||
        !check_timing() || !check_restore_faults() || !check_idle_and_loss()) return 1;
    puts("PASS: Reentry 2 one-shot restore, retained fault and strict admission (host fake)");
    return 0;
}
