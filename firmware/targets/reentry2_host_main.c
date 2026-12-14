/* Real linked owners with the host fake on the USB/class side. */
#include "assembly.h"
#include "mm2_diag_fake.h"
#include "oracle.h"
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

enum {
    BYTES_HEADER = 4 * O_WORDS, WORDS_ROW = 6, BYTES_ROW = 4 * WORDS_ROW,
    FRAME_MAX = BYTES_HEADER + MM2_ROWS * BYTES_ROW, TICKS_MAX = 256,
    QUIET_TICKS = 8, DRAIN_CHUNK = 19
};
typedef struct { uint32_t w[O_WORDS + MM2_ROWS * WORDS_ROW]; } receipt;
typedef struct {
    mm2_assembly app;
    uint32_t old;
    receipt got[7];
} test_state;

static const uint64_t token = UINT64_C(0x79B23FAC105673DE);
static const uint32_t tags[7] = {
    0xD19608A3u, 0x9413EE24u, 0x07DE5265u, 0x524615CBu,
    0xAF00F963u, 0x8BFE412Du, 0xCB7D4921u
};

#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); return false; } \
} while (0)

static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint64_t u64_at(const uint32_t *p, unsigned lo) {
    return (uint64_t)p[lo] | (uint64_t)p[lo + 1] << 32;
}

static void tick(mm2_assembly *a) {
    mm2_fake_advance_us(&a->device, 1);
    mm2_tick(a);
}

static bool quiet(mm2_assembly *a, unsigned count) {
    uint8_t stray[4];
    for (unsigned i = 0; i < count; ++i) {
        tick(a);
        if (mm2_fake_take_midi(&a->device, stray) ||
            mm2_fake_take_cdc(&a->device, stray, sizeof stray)) return false;
    }
    return true;
}

/* Model short CDC writes and reads; never resend an already admitted byte. */
static bool transfer(mm2_assembly *a, const char *input, uint8_t frame[FRAME_MAX + 1],
                     size_t fixed, size_t *received) {
    const size_t count = strlen(input);
    size_t sent = 0, used = 0, need = fixed;
    for (unsigned i = 0; i < TICKS_MAX; ++i) {
        if (sent < count) {
            const size_t left = count - sent;
            sent += mm2_fake_put_cdc(&a->device, (const uint8_t *)input + sent,
                                    left < 3 ? left : 3);
        }
        tick(a);
        uint8_t unexpected[4];
        if (mm2_fake_take_midi(&a->device, unexpected)) return false;
        const size_t room = FRAME_MAX + 1 - used;
        used += mm2_fake_take_cdc(&a->device, frame + used,
                                 room < DRAIN_CHUNK ? room : DRAIN_CHUNK);
        if (!fixed && used >= BYTES_HEADER && !need) {
            if (memcmp(frame, "R2S1", 4) != 0) return false;
            const uint32_t rows = le32(frame + 4 * O_nrow);
            if (rows > MM2_ROWS) return false;
            need = BYTES_HEADER + BYTES_ROW * rows;
        }
        if (need && used >= need) {
            *received = used;
            return sent == count && used == need && quiet(a, QUIET_TICKS);
        }
    }
    return false;
}

static bool text_command(mm2_assembly *a, const char *input, const char *expected) {
    uint8_t frame[FRAME_MAX + 1];
    size_t n;
    return transfer(a, input, frame, strlen(expected), &n) &&
           memcmp(frame, expected, n) == 0;
}

static uint32_t materialize(int32_t value, uint32_t g) {
    if (value == O_OLD) return g;
    if (value == O_NEW) return g + 1;
    return (uint32_t)value;
}

static bool compare(const test_state *t, unsigned step, const receipt *r) {
    const uint32_t *w = r->w;
    const unsigned indices[10] = {
        O_phase, O_nrow, O_musicRX, O_wireRouterCalls, O_musicTX, O_xMask,
        O_staged, O_cancelled, O_injected, O_liveG
    };
    if (!t->old || t->old == UINT32_MAX || w[O_magic4] != UINT32_C(0x31533252) ||
        w[O_challenge] != tags[step] || w[O_intent] != 1 || w[O_rev] != 1 ||
        w[O_enable] != 1 || w[O_fault] || w[O_slotFull] || w[O_staleSinkCalls] ||
        w[O_cdcDiscardBytes] || u64_at(w, O_tokenLo) != (step ? token : 0) ||
        w[O_armG] != (step ? t->old : 0)) return false;

    const uint64_t now = u64_at(w, O_uptimeUsLo);
    if (!now || (step && now <= u64_at(t->got[step - 1].w, O_uptimeUsLo))) return false;
    for (unsigned i = 0; i < 10; ++i) {
        if (w[indices[i]] != materialize(o_snapshots[step][i], t->old)) return false;
    }

    if (step < 4) {
        for (unsigned i = O_savedUsLo; i <= O_admitOrder; ++i)
            if (w[i]) return false;
    } else {
        const uint64_t saved = u64_at(w, O_savedUsLo), replay = u64_at(w, O_replayUsLo);
        const uint64_t off = u64_at(w, O_offUsLo), on = u64_at(w, O_onUsLo);
        if (!saved || saved < u64_at(t->got[3].w, O_uptimeUsLo) || saved != replay ||
            replay > off || off >= on || on > now || on - off < UINT64_C(1000000) ||
            on - off > UINT64_C(1500000)) return false;
        if (!w[O_resetQueued] || w[O_resetQueued] != w[O_resetApplied] ||
            w[O_mounts] != 1 || w[O_appliedAtMount] != w[O_resetApplied] ||
            !w[O_onOrder] || w[O_onOrder] >= w[O_lastQueueOrder] ||
            w[O_lastQueueOrder] >= w[O_lastApplyOrder] ||
            w[O_lastApplyOrder] >= w[O_mountOrder] ||
            w[O_mountOrder] >= w[O_admitOrder]) return false;
        if (step > 4 && memcmp(w + O_savedUsLo, t->got[4].w + O_savedUsLo,
              (O_admitOrder - O_savedUsLo + 1) * sizeof w[0]) != 0) return false;
    }

    for (unsigned i = 0; i < w[O_nrow]; ++i) {
        for (unsigned j = 0; j < WORDS_ROW; ++j) {
            if (w[O_WORDS + i * WORDS_ROW + j] != materialize(o_rows[i][j], t->old))
                return false;
        }
    }
    if (step) {
        const uint32_t *prev = t->got[step - 1].w;
        if (memcmp(w + O_WORDS, prev + O_WORDS,
                   prev[O_nrow] * WORDS_ROW * sizeof w[0]) != 0) return false;
    }
    return true;
}

static bool capture(mm2_assembly *a, unsigned i, receipt *r, size_t *n) {
    char request[12];
    uint8_t frame[FRAME_MAX + 1];
    CHECK(snprintf(request, sizeof request, "R %08" PRIX32 "\n", tags[i]) == 11);
    CHECK(transfer(a, request, frame, 0, n));
    for (size_t j = 0; j < *n / 4; ++j) r->w[j] = le32(frame + j * 4);
    return true;
}

static bool read_at(test_state *t, unsigned i) {
    size_t n = 0;
    CHECK(capture(&t->app, i, &t->got[i], &n));
    if (i == 0) t->old = t->got[0].w[O_liveG];
    if (!compare(t, i, &t->got[i])) {
        fprintf(stderr, "FAIL J%u: phase=%" PRIu32 " liveG=%" PRIu32
                " fault=%" PRIu32 " nrow=%" PRIu32 "\n", i, t->got[i].w[O_phase],
                t->got[i].w[O_liveG], t->got[i].w[O_fault], t->got[i].w[O_nrow]);
        return false;
    }
    printf("J%u tag=%08" PRIX32 " g=%" PRIu32 " rows=%" PRIu32 " rx/tx=%" PRIu32
           "/%" PRIu32 " x=%" PRIu32 " (%zu bytes)\n", i, tags[i], t->got[i].w[O_liveG],
           t->got[i].w[O_nrow], t->got[i].w[O_musicRX], t->got[i].w[O_musicTX],
           t->got[i].w[O_xMask], n);
    return true;
}

static bool midi_step(mm2_assembly *a, unsigned i) {
    uint8_t got[4], stray[4];
    CHECK(mm2_fake_put_midi(&a->device, o_sends[i]));
    if (!o_receives[i][0]) return quiet(a, QUIET_TICKS);
    for (unsigned turns = 0; turns < TICKS_MAX; ++turns) {
        tick(a);
        if (mm2_fake_take_cdc(&a->device, stray, sizeof stray)) return false;
        if (mm2_fake_take_midi(&a->device, got))
            return memcmp(got, o_receives[i], sizeof got) == 0 && quiet(a, QUIET_TICKS);
    }
    return false;
}

static bool baseline(test_state *t) {
    CHECK(mm2_boot(&t->app));
    mm2_fake_advance_us(&t->app.device, UINT64_C(1000000));
    mm2_fake_configure(&t->app.device);
    CHECK(quiet(&t->app, QUIET_TICKS));
    mm2_fake_advance_us(&t->app.device, UINT64_C(250000));
    return quiet(&t->app, QUIET_TICKS);
}

static bool arm(test_state *t) {
    char request[20], reply[20];
    CHECK(snprintf(request, sizeof request, "A %016" PRIX64 "\n", token) == 19);
    CHECK(snprintf(reply, sizeof reply, "K %016" PRIX64 "\n", token) == 19);
    CHECK(text_command(&t->app, request, reply));
    return true;
}

static bool approach_cut(test_state *t, bool seed) {
    CHECK(read_at(t, 0) && arm(t) && read_at(t, 1));
    CHECK(midi_step(&t->app, 0) && read_at(t, 2));
    CHECK(midi_step(&t->app, 1) && midi_step(&t->app, 2) && read_at(t, 3));
    if (seed) {
        /* Extra old class bytes are known only in this fake. No app RX after marker. */
        static const uint8_t old_packet[4] = {0x09,0x90,0x22,0x0B};
        static const uint8_t old_cdc[] = "R DEADD0AD\n";
        CHECK(mm2_fake_put_midi(&t->app.device, o_sends[3]));
        CHECK(mm2_fake_put_midi(&t->app.device, old_packet));
        CHECK(mm2_fake_put_cdc(&t->app.device, old_cdc, sizeof old_cdc - 1) ==
              sizeof old_cdc - 1);
        CHECK(quiet(&t->app, QUIET_TICKS));
    } else {
        CHECK(midi_step(&t->app, 3));
    }
    mm2_fake_advance_us(&t->app.device, UINT64_C(1000000));
    return quiet(&t->app, QUIET_TICKS);
}

static bool closed_gate(const test_state *t) {
    const uint32_t fresh = t->old + 1;
    return t->app.rx_gen != fresh && t->app.tx_gen != fresh && !t->app.local.injected;
}

static bool comparator_negatives(const test_state *t) {
    /* Mutate archived observations, never the expected oracle. */
    const unsigned changed[] = {
        O_WORDS + 13 * WORDS_ROW + 5, /* loses A's original pitch on release */
        O_xMask, O_liveG, O_challenge, O_lastApplyOrder,
        O_WORDS + 16 * WORDS_ROW + 2, /* restamps the stale event as fresh */
        O_cancelled, O_musicRX, O_tokenLo
    };
    const uint32_t bad[] = {
        0x804300u, 0, t->old, tags[3], 0, t->old + 1, 0, 5, (uint32_t)token ^ 1u
    };
    CHECK(compare(t, 4, &t->got[4]));
    for (size_t i = 0; i < sizeof changed / sizeof *changed; ++i) {
        receipt r = t->got[4];
        CHECK(r.w[changed[i]] != bad[i]);
        r.w[changed[i]] = bad[i];
        CHECK(!compare(t, 4, &r));
    }
    puts("PASS archived comparator rejects wrong release/B/g/tag/reset/stale/cancel/RX/token");
    return true;
}

static bool positive(test_state *t, bool split, bool seed, bool live_fault) {
    CHECK(approach_cut(t, seed));
    CHECK(closed_gate(t));
    mm2_fake_reset_queued(&t->app.device);
    if (split) CHECK(quiet(&t->app, QUIET_TICKS) && closed_gate(t));
    mm2_fake_reset_processed(&t->app.device);
    if (split) CHECK(quiet(&t->app, QUIET_TICKS) && closed_gate(t));
    mm2_fake_configure(&t->app.device);
    CHECK(quiet(&t->app, QUIET_TICKS) && read_at(t, 4));
    CHECK(midi_step(&t->app, 4) && midi_step(&t->app, 5) && read_at(t, 5));
    if (live_fault) {
        static const uint8_t wrong_cable[4] = {0x19,0x90,0x29,0x12};
        size_t n = 0;
        receipt fresh = {{0}};
        CHECK(mm2_fake_put_midi(&t->app.device, wrong_cable));
        CHECK(quiet(&t->app, QUIET_TICKS) && capture(&t->app, 6, &fresh, &n));
        CHECK(fresh.w[O_challenge] == tags[6] && fresh.w[O_phase] == MM2_P_FAIL &&
              fresh.w[O_fault] && fresh.w[O_musicRX] == 6 &&
              fresh.w[O_nrow] == t->got[5].w[O_nrow] &&
              memcmp(fresh.w + O_WORDS, t->got[5].w + O_WORDS,
                     n - BYTES_HEADER) == 0 && !compare(t, 6, &fresh));
        puts("PASS terminal reread reports new sticky fault, not cached success (fake USB)");
        return true;
    }
    mm2_fake_advance_us(&t->app.device, UINT64_C(250000));
    CHECK(quiet(&t->app, QUIET_TICKS) && read_at(t, 6));
    mm2_fake_advance_us(&t->app.device, UINT64_C(250000));
    CHECK(quiet(&t->app, QUIET_TICKS));
    CHECK(comparator_negatives(t));
    puts(seed ? "PASS seeded old fake class bytes discarded, seven reads, 23 rows (fake USB)"
              : split ? "PASS split reset fence, seven reads, 23 rows (fake USB)"
                      : "PASS coalesced reset fence, seven reads, 23 rows (fake USB)");
    return true;
}

static bool bad_fence(test_state *t, const char *mode) {
    CHECK(approach_cut(t, false));
    CHECK(closed_gate(t));
    if (strcmp(mode, "no-reset") != 0) {
        mm2_fake_reset_queued(&t->app.device);
        mm2_fake_configure(&t->app.device);
        if (strcmp(mode, "mount-early") == 0) mm2_fake_reset_processed(&t->app.device);
    }
    CHECK(quiet(&t->app, QUIET_TICKS) && closed_gate(t));
    /* Config evidence alone must not release g+1 traffic, even if fake queues data. */
    (void)mm2_fake_put_midi(&t->app.device, o_sends[4]);
    CHECK(quiet(&t->app, QUIET_TICKS) && closed_gate(t));
    CHECK(t->app.local.wire_router_calls == 3 && t->app.local.staged == 1 &&
          t->app.local.cancelled == 1 && (t->app.local.x_mask & 2) != 0);
    printf("PASS fresh bind/traffic blocked: %s (fake USB)\n", mode);
    return true;
}

static bool parser(test_state *t) {
    CHECK(text_command(&t->app, "A 0000000000000000\n", "N 01\n"));
    CHECK(text_command(&t->app, "r ABCDEFFD\n", "N 01\n"));
    CHECK(text_command(&t->app, "R ABCDEFFD\r\n", "N 01\n"));
    CHECK(text_command(&t->app, "A 00000000000000001\n", "N 01\n"));
    CHECK(read_at(t, 0) && arm(t));
    CHECK(text_command(&t->app, "A 79B23FAC105673DE\n", "N 02\n"));
    CHECK(text_command(&t->app, "A 79B23FAC105673DF\n", "N 02\n"));
    CHECK(read_at(t, 1));
    puts("PASS fragmented, malformed and duplicate ARM framing (fake USB)");
    return true;
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    static test_state t;
    if (!baseline(&t)) return 1;
    const char *mode = argv[1];
    bool ok;
    if (strcmp(mode, "coalesced") == 0) ok = positive(&t, false, false, false);
    else if (strcmp(mode, "split") == 0) ok = positive(&t, true, false, false);
    else if (strcmp(mode, "seeded") == 0) ok = positive(&t, false, true, false);
    else if (strcmp(mode, "live-fault") == 0) ok = positive(&t, false, false, true);
    else if (strcmp(mode, "parser") == 0) ok = parser(&t);
    else if (strcmp(mode, "no-reset") == 0 || strcmp(mode, "queued-only") == 0 ||
             strcmp(mode, "mount-early") == 0) ok = bad_fence(&t, mode);
    else return 2;
    return ok ? 0 : 1;
}
