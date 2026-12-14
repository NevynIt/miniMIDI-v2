#include "core.h"

#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", \
    __func__, __LINE__, #x); return false; } } while (0)

static const uint8_t grant[8] = {0x40,0x5e,0x34,0x12,1,2,0,0};
static const uint8_t wrong_key[8] = {0x40,0x5e,0x35,0x12,1,2,0,0};
static const uint8_t bad_grant[8] = {0x40,0x5e,0,0,1,2,0,0};
static const uint8_t set1[8] = {1,0x0b,1,0,1,0,0,0};
static const uint8_t get1[8] = {0x81,0x0a,0,0,1,0,1,0};
static const uint8_t g0r[8] = {0xc0,0x51,0x78,0x56,1,2,0x80,0};
static const uint8_t g1r[8] = {0xc0,0x51,0x79,0x56,1,2,0x80,0};
static const uint8_t p1read[8] = {0xc0,0x50,1,0,1,0,0,1};

static uint32_t word(const uint8_t *p, unsigned i)
{
    p += 4*i;
    return (uint32_t)p[0] | (uint32_t)p[1]<<8 |
           (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}

static bool init(mm_pcm1 *d)
{
    CHECK(mm_pcm1_init(d) && d->gate.cookie != 0);
    d->fake_us = UINT64_C(0x100000abc);
    p1g_edge(d, false, true, false, false, d->fake_us);
    p1g_queue(d, E0_EV_RESET, true, 0, NULL, false);
    CHECK(!p1g_pop(d, E0_EV_RESET, 0, NULL, false));
    p1_reset(d);
    p1_mount(d, true);
    return true;
}

static uint32_t capture(mm_pcm1 *d, const uint8_t r[8], bool dirty, bool reset,
                        bool coherent)
{
    p1g_edge(d, true, reset, dirty, false, d->fake_us);
    return p1g_capture(d, r, coherent, d->fake_us);
}

static void dispatch(mm_pcm1 *d, uint32_t n, const uint8_t r[8])
{
    p1g_queue(d, E0_EV_SETUP, true, n, r, true);
    (void)p1g_pop(d, E0_EV_SETUP, n, r, true);
    p1g_dispatch(d, n, r, true, 1, d->fake_us);
}

static enum p1_request activate(mm_pcm1 *d, uint64_t now)
{
    enum p1_request action = P1_REQ_STALL;
    if (p1g_spend(d, set1, true, 1, now)) {
        action = p1_set_begin(d, 1, 1, 1, 0);
        if (action != P1_REQ_CLASS) p1g_class_result(d, false);
    }
    return action;
}

enum variant {
    OK, PRE_OLD, PENDING_OLD, SIE_RESET, TORN, BAD_K, QUEUE_SETUP_FAIL, SKIP_GRANT, WRONG_STAGE_K,
    DATA_ZLP, BAD_BANK, LOST_SUBMIT, NO_STATUS_IRQ, CO_SETUP, CO_RESET, WRONG_RESULT, NO_FIFO,
    WRONG_TICKET, NO_CONSUME, WRONG_CONTEXT, CALLBACK_FALSE, GRANT_REPLAY, GET_BETWEEN,
    OLD_BANK_AT_COMMIT, DIRTY_AT_SPEND, CHANGE_CONFIG, UNQUEUED, NEWER_NEXT, LOST_NEXT, WRONG_NEXT,
    EXPIRED, LAST_IN_WINDOW, CLOCK_BACK, LATE_DISPATCH, SKIP_NEXT, BEFORE_PRIME, PRIME_CROSS,
    PREPARED_EDGE, CLASS_FAIL, VARIANTS
};

static bool stage_grant(mm_pcm1 *d, enum variant v)
{
    if (v == PENDING_OLD) p1g_queue(d, E0_EV_TRANSFER, true, 0, NULL, false);
    const uint8_t *r = v == BAD_K ? bad_grant : grant;
    ++d->fake_us;
    const uint32_t n = capture(d, r, v == PRE_OLD, v == SIE_RESET, v != TORN);
    if (v == PRE_OLD || v == PENDING_OLD || v == SIE_RESET || v == TORN || v == BAD_K) {
        CHECK(d->gate.gate == G_FAILED && d->gate.failure != G_NONE && !d->gate.flags);
        return true;
    }
    if (v == SKIP_GRANT || v == QUEUE_SETUP_FAIL) {
        p1g_queue(d, E0_EV_SETUP, v != QUEUE_SETUP_FAIL, n, r, true);
        if (v == SKIP_GRANT) {
            (void)p1g_pop(d, E0_EV_SETUP, n, r, true);
            p1g_skip(d, n);
        }
        CHECK(d->gate.gate == G_FAILED && !d->gate.flags);
        return true;
    }
    dispatch(d, n, r);
    CHECK(d->gate.gate == G_TRACKING && d->gate.flags == 1 && d->gate.key == 0x1234);
    if (v != DATA_ZLP) p1g_status_begin(d, v == WRONG_STAGE_K ? wrong_key : r, true, d->fake_us);
    p1g_status_bank(d, v != BAD_BANK, false);
    p1g_status_submitted(d, v != LOST_SUBMIT, false);
    p1g_dispatch_end(d, true);
    if (v >= WRONG_STAGE_K && v <= LOST_SUBMIT) {
        CHECK(d->gate.gate == G_FAILED && !d->gate.terminal);
        return true;
    }
    CHECK(d->gate.ep.phase == E0_ARMED && d->gate.gate == G_TRACKING && d->gate.flags == 3);
    if (v == NO_STATUS_IRQ) {
        p1g_tick(d, d->fake_us + G_DEADLINE_US);
        CHECK(d->gate.gate == G_FAILED && d->gate.failure == G_EXPIRY_OR_CLOCK);
        return true;
    }
    ++d->fake_us;
    if (v == CO_SETUP || v == CO_RESET) {
        p1g_edge(d, v == CO_SETUP, v == CO_RESET, false, false, d->fake_us);
        CHECK(!p1g_status_irq(d, true, true, d->fake_us) && d->gate.gate == G_FAILED);
        return true;
    }
    const uint32_t term = p1g_status_irq(d, true, false, d->fake_us);
    CHECK(term == n && p1g_status_done(d, term, true, false) && d->gate.flags == 7);
    p1g_queue(d, E0_EV_TRANSFER, v != NO_FIFO, term + (v == WRONG_TICKET ? 1u : 0u),
              NULL, v != WRONG_RESULT);
    if (v >= WRONG_RESULT && v <= WRONG_TICKET) {
        CHECK(d->gate.gate == G_FAILED && d->gate.flags == 7);
        return true;
    }
    CHECK(d->gate.gate == G_TRACKING && d->gate.flags == 15);
    if (v == NO_CONSUME) {
        p1g_tick(d, d->fake_us + G_DEADLINE_US);
        CHECK(d->gate.gate == G_FAILED && d->gate.failure == G_EXPIRY_OR_CLOCK);
        return true;
    }
    CHECK(p1g_pop(d, E0_EV_TRANSFER, term, NULL, true));
    p1g_status_context(d, v == WRONG_CONTEXT ? wrong_key : grant, true);
    if (v == OLD_BANK_AT_COMMIT) d->fake_hw.ctrl = P1_CTRL_AVAIL;
    ++d->fake_us;
    p1g_status_finish(d, v != CALLBACK_FALSE, true, 1, d->fake_us);
    if (v == WRONG_CONTEXT || v == CALLBACK_FALSE || v == OLD_BANK_AT_COMMIT) {
        CHECK(d->gate.gate == G_FAILED && !d->gate.terminal);
        return true;
    }
    CHECK(d->gate.gate == G_ELIGIBLE && d->gate.flags == 63 &&
          d->gate.terminal == n && d->gate.grant_ord == 1 && d->gate.arms_terminal == 0);
    CHECK(d->words[P1_W_EPOCH] == 0 && d->words[P1_W_ALT] == 0 && d->words[P1_W_N_ARM] == 0);
    return true;
}

static bool prime(mm_pcm1 *d, uint8_t packet[P1_PACKET])
{
    CHECK(p1g_prime(d, false, d->fake_us) && p1_preload(d, packet));
    CHECK(p1_submit_allowed(d, 96, 96, false) && p1g_prime(d, false, d->fake_us));
    const uint32_t ctrl = P1_CTRL_AVAIL | P1_CTRL_FULL | P1_PACKET;
    const uint16_t first = (uint16_t)(packet[0] | (uint16_t)packet[1]<<8);
    d->fake_hw.ctrl = ctrl;
    p1_arm(d, ctrl, 1, first);
    CHECK(d->words[P1_W_FAULT] == 0);
    return true;
}

static bool grant_and_spend(mm_pcm1 *d, uint8_t packet[P1_PACKET], enum variant v)
{
    CHECK(stage_grant(d, v));
    if (d->gate.gate == G_FAILED) return true;
    ++d->fake_us;
    if (v == EXPIRED || v == LAST_IN_WINDOW || v == LATE_DISPATCH)
        d->fake_us = d->gate.setup_us + 249999u + (v == EXPIRED ? 1u : 0u);
    if (v == CLOCK_BACK) d->fake_us = d->gate.setup_us - 1;
    if (v == CHANGE_CONFIG) {
        p1g_lifecycle(d);
        p1_mount(d, false);
    }
    if (v == UNQUEUED) p1g_edge(d, false, false, false, true, d->fake_us);
    const uint8_t *r = v == GRANT_REPLAY ? wrong_key : v == GET_BETWEEN ? g1r :
                       v == WRONG_NEXT ? get1 : set1;
    uint32_t n = capture(d, r, false, false, true);
    if (v == NEWER_NEXT) (void)capture(d, set1, false, false, true);
    if (v == LOST_NEXT || v == SKIP_NEXT) {
        p1g_queue(d, E0_EV_SETUP, v == SKIP_NEXT, n, r, true);
        if (v == SKIP_NEXT) {
            (void)p1g_pop(d, E0_EV_SETUP, n, r, true);
            p1g_skip(d, n);
        }
    } else {
        if (v == LATE_DISPATCH) ++d->fake_us;
        dispatch(d, n, r);
    }
    if (v == GET_BETWEEN) {
        CHECK(p1g_snapshot(d, r, true, 1, d->fake_us));
        CHECK(word(d->gate.reply, G_STATE) == G_FAILED && word(d->gate.reply, G_CONSUME_ORD) == 0);
    }
    if (v == DIRTY_AT_SPEND) d->fake_hw.ctrl = P1_CTRL_AVAIL;
    const enum p1_request got = activate(d, d->fake_us);
    if (v >= GRANT_REPLAY && v <= SKIP_NEXT && v != LAST_IN_WINDOW) {
        p1g_dispatch_end(d, false);
        CHECK(got == P1_REQ_STALL && d->gate.gate == G_FAILED && d->gate.failure != G_NONE &&
              !d->gate.consume_ord && d->words[P1_W_N_ARM] == 0 && d->words[P1_W_EPOCH] == 0);
        if (v == EXPIRED || v == CLOCK_BACK || v == LATE_DISPATCH) CHECK(d->gate.failure == G_EXPIRY_OR_CLOCK);
        return true;
    }
    CHECK(got == P1_REQ_CLASS && d->gate.gate == G_SPENT && d->gate.consume_ord == 2 &&
          d->gate.consume_seq == d->gate.grant_seq + 1 && d->gate.start_ord != 0 &&
          d->gate.arms_consume == 0 && d->words[P1_W_N_ARM] == 0);
    if (v == BEFORE_PRIME)
        p1g_edge(d, false, true, false, false, d->fake_us);
    if (v == BEFORE_PRIME || v == PRIME_CROSS || v == PREPARED_EDGE || v == CLASS_FAIL) {
        if (v == PREPARED_EDGE) {
            d->fake_hw.flags = 1; d->fake_hw.iso = true;
            CHECK(p1g_prime(d, false, d->fake_us) && p1_preload(d, packet) &&
                  p1_submit_allowed(d,96,96,false) && d->prepared);
        }
        if (v != CLASS_FAIL) CHECK(!p1g_prime(d, v != BEFORE_PRIME, d->fake_us));
        p1g_class_result(d, false);
        p1_set_done(d, false);
        p1g_dispatch_end(d, false);
        CHECK(d->gate.gate == G_SPENT && d->gate.failure != G_NONE &&
              !d->gate.first_ticket && !d->words[P1_W_N_ARM] && !d->gate.priming);
        CHECK(activate(d, d->fake_us) == P1_REQ_STALL);
        return true;
    }
    d->fake_hw.flags = 1;
    d->fake_hw.iso = true;
    CHECK(prime(d, packet));
    p1g_class_result(d, true);
    p1_set_done(d, true);
    p1g_dispatch_end(d, true);
    CHECK(d->gate.first_ticket == 1 && d->gate.failure == G_NONE &&
          d->gate.start_ord == d->words[P1_W_START_ORD] && d->words[P1_W_FAULT] == 0);
    return true;
}

static bool read_p(mm_pcm1 *d, uint16_t key)
{
    CHECK(p1_snapshot(d, 0xc0, 0x50, key, 1, 256));
    CHECK(memcmp(d->reply, "P1S1", 4) == 0 && word(d->reply, 1) == key &&
          word(d->reply, P1_W_CONFIG) == 1 && !word(d->reply, 62) && !word(d->reply, 63));
    return true;
}

static bool read_g(mm_pcm1 *d, const uint8_t r[8])
{
    ++d->fake_us;
    uint32_t seq = capture(d, r, false, false, true);
    dispatch(d, seq, r);
    const bool ok = p1g_snapshot(d, r, true, 1, d->fake_us);
    p1g_dispatch_end(d, ok);
    CHECK(ok && memcmp(d->gate.reply, "G1S1", 4) == 0);
    return true;
}

/* Raw process seam: J0(256) G0(128) G1(128) J1(256). */
static bool gates(bool emit)
{
    mm_pcm1 d;
    uint8_t first[96];
    CHECK(init(&d));
    for (unsigned i=0; i<128; ++i) {
        uint32_t n = capture(&d, set1, false, false, true);
        dispatch(&d, n, set1);
        CHECK(activate(&d, d.fake_us) == P1_REQ_STALL);
        p1g_dispatch_end(&d, false);
    }
    CHECK(d.gate.denied == 128 && !d.gate.failure && !d.words[P1_W_N_ARM] &&
          !d.words[P1_W_EPOCH] && !d.words[P1_W_FAULT] && !d.words[P1_W_REFUSE]);
    uint32_t request = capture(&d, p1read, false, false, true);
    dispatch(&d, request, p1read);
    CHECK(read_p(&d, 1));
    p1g_dispatch_end(&d, true);
    if (emit) CHECK(fwrite(d.reply, 1, 256, stdout) == 256);
    CHECK(read_g(&d, g0r));
    const uint32_t seq = word(d.gate.reply, 6);
    CHECK(word(d.gate.reply, 1) == 0x5678 && word(d.gate.reply, 11) == 0 &&
          word(d.gate.reply, 13) == 128 && !word(d.gate.reply, 31));
    for (unsigned i=14; i<=30; ++i) CHECK(word(d.gate.reply,i)==0);
    if (emit) CHECK(fwrite(d.gate.reply, 1, 128, stdout) == 128);
    CHECK(grant_and_spend(&d, first, OK));
    CHECK(read_g(&d, g1r));
    CHECK(word(d.gate.reply, 1) == 0x5679 && word(d.gate.reply, 6) == seq + 3 &&
          word(d.gate.reply, 11) == 3 && word(d.gate.reply, 12) == 0 &&
          word(d.gate.reply, 13) == 128 && word(d.gate.reply, 14) == 0x1234 &&
          word(d.gate.reply, 15) == seq + 1 && word(d.gate.reply, 16) == seq + 1 &&
          word(d.gate.reply, 17) == seq + 2 && word(d.gate.reply, 18) == 1 &&
          word(d.gate.reply, 19) == 2 && word(d.gate.reply, 26) == 0 &&
          word(d.gate.reply, 27) == 0 && word(d.gate.reply, 30) == 63);
    if (emit) CHECK(fwrite(d.gate.reply, 1, 128, stdout) == 128);
    request = capture(&d, get1, false, false, true);
    dispatch(&d, request, get1);
    p1g_dispatch_end(&d, true);
    ++d.fake_us;
    request = capture(&d, p1read, false, false, true);
    dispatch(&d, request, p1read);
    CHECK(read_p(&d, 2));
    p1g_dispatch_end(&d, true);
    CHECK(word(d.reply, P1_W_EPOCH) == 1 && word(d.reply, P1_W_N_ARM) == 1 &&
          word(d.reply, P1_W_FIRST_TICKET) == word(d.gate.reply, 29) &&
          word(d.reply, P1_W_START_ORD) == word(d.gate.reply, 28) &&
          word(d.reply, P1_W_LIVE) == 1 && word(d.reply, P1_W_LIVE+5) == 0x8460);
    if (emit) CHECK(fwrite(d.reply, 1, 256, stdout) == 256);
    return true;
}

static uint32_t iso_done(mm_pcm1 *d, bool committed, bool wrong)
{
    d->fake_hw.ctrl = P1_PACKET;
    d->fake_hw.pending = true;
    const uint32_t tag = p1_irq(d, d->fake_hw);
    d->fake_hw.pending = false;
    p1_queue_result(d, committed, true, P1_PACKET, wrong ? tag+1u : tag);
    return tag;
}

static bool pcm(bool emit, bool stop_raw)
{
    mm_pcm1 d;
    uint8_t packet[P1_PACKET];
    CHECK(init(&d) && grant_and_spend(&d, packet, OK));
    for (unsigned p=0; p<=P1_BURST; ++p) {
        for (unsigned i=0; i<P1_SAMPLES; ++i) {
            unsigned sample=0x8000 | ((p*48+i)&0xfff);
            CHECK(packet[2*i] == (sample & 255) && packet[2*i+1] == (sample>>8));
        }
        if (p == P1_BURST) break;
        if (emit) CHECK(fwrite(packet, 1, sizeof packet, stdout) == sizeof packet);
        const uint32_t tag = iso_done(&d, true, false);
        CHECK(tag == p+1 && p1_consume_begin(&d, true, P1_PACKET, tag));
        CHECK(prime(&d, packet));
        p1_consume_end(&d);
    }
    ++d.fake_us;
    CHECK(read_p(&d, 3) && word(d.reply, P1_W_N_ARM) == 65 && word(d.reply, P1_W_N_HW) == 64 &&
          word(d.reply, P1_W_N_SW) == 64 && word(d.reply, P1_W_N_CANCEL) == 0 &&
          word(d.reply, P1_W_REFS) == 0 && word(d.reply, P1_W_LIVE+2) == 64 &&
          word(d.reply, P1_W_LIVE) == 65 && word(d.reply, P1_W_LIVE+5) == 0x8460);
    if (stop_raw) CHECK(fwrite(d.reply, 1, 256, stdout) == 256);
    CHECK(p1_set_begin(&d, 1, 0, 1, 0) == P1_REQ_CLASS);
    p1_set_done(&d, true);
    ++d.fake_us;
    mm_pcm1_service(&d);
    CHECK(read_p(&d, 4) && word(d.reply, P1_W_STOP) == P1_RETIRE_BLOCKED &&
          word(d.reply, P1_W_ENTRY) == 65 && word(d.reply, P1_W_FENCE_OWN) == 1 &&
          !word(d.reply,P1_W_TERMINAL) && !word(d.reply,P1_W_CANCEL_ACK));
    if (stop_raw) CHECK(fwrite(d.reply, 1, 256, stdout) == 256);
    CHECK(activate(&d, d.fake_us) == P1_REQ_STALL && d.words[P1_W_ALT] == 0 &&
          d.words[P1_W_N_ARM] == 65 && d.words[P1_W_EPOCH] == 1 && d.words[P1_W_REFUSE] == 1);
    ++d.fake_us;
    if (stop_raw) CHECK(read_p(&d, 5) && fwrite(d.reply, 1, 256, stdout) == 256);
    return true;
}

static bool wrong_iso(void)
{
    mm_pcm1 d;
    uint8_t packet[P1_PACKET];
    CHECK(init(&d) && grant_and_spend(&d, packet, OK));
    const uint32_t tag = iso_done(&d, true, true);
    CHECK(tag == 1 && d.words[P1_W_N_HW] == 0 && (d.words[P1_W_FAULT] & P1_F_OWNER));
    CHECK(!p1_consume_begin(&d, true, 96, tag));
    CHECK(d.words[P1_W_N_ARM] == 1 && d.words[P1_W_N_SW] == 0);
    return true;
}

static bool retired(bool no_queue)
{
    mm_pcm1 d;
    uint8_t packet[P1_PACKET];
    CHECK(init(&d) && grant_and_spend(&d, packet, OK));
    CHECK(p1_set_begin(&d, 1, 0, 1, 0) == P1_REQ_CLASS);
    p1_set_done(&d, true);
    const uint32_t tag = iso_done(&d, !no_queue, false);
    mm_pcm1_service(&d);
    if (no_queue) {
        CHECK(d.words[P1_W_STOP] == P1_RETIRE_BLOCKED && !d.words[P1_W_TERMINAL]);
    } else {
        CHECK(d.words[P1_W_STOP] == P1_PENDING && !p1_consume_begin(&d, true, 96, tag));
        p1_consume_end(&d);
        mm_pcm1_service(&d);
        CHECK(d.words[P1_W_STOP] == P1_COMPLETED && d.words[P1_W_TERMINAL] == tag &&
              d.words[P1_W_TERMINAL_IRQ] == tag && d.words[P1_W_TERMINAL_SW] == tag);
    }
    CHECK(activate(&d, d.fake_us) == P1_REQ_STALL && d.words[P1_W_N_ARM] == 1 &&
          d.words[P1_W_EPOCH] == 1 && d.words[P1_W_N_CANCEL] == 0);
    return true;
}

static int emit_clock(const char *which)
{
    uint8_t bytes[14];
    uint8_t req = 1;
    uint16_t value = 0x0100, length = 4;
    if (!strcmp(which,"range")) { req = 2; length = 14; }
    else if (!strcmp(which,"valid")) { value = 0x0200; length = 1; }
    else if (strcmp(which,"cur")) return 1;
    return p1_clock_read(0xa1,req,value,0x1000,length,bytes)==length &&
           fwrite(bytes,1,length,stdout)==length ? 0 : 1;
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1],"--device"))
        return fwrite(p1_device_descriptor,1,18,stdout)==18 ? 0 : 1;
    if (argc == 2 && !strcmp(argv[1],"--config"))
        return fwrite(p1_config_descriptor,1,127,stdout)==127 ? 0 : 1;
    if (argc == 3 && !strcmp(argv[1],"--clock")) return emit_clock(argv[2]);
    if (argc == 3 && !strcmp(argv[1],"--burst") && !strcmp(argv[2],"1")) return pcm(true,false) ? 0 : 1;
    if (argc == 2 && !strcmp(argv[1],"--gate")) return gates(true) ? 0 : 1;
    if (argc == 2 && !strcmp(argv[1],"--stop-blocked")) return pcm(false,true) ? 0 : 1;
    if (argc != 1 || !gates(false) || !pcm(false,false) || !wrong_iso() ||
        !retired(false) || !retired(true)) return 1;
    for (enum variant v=OK; v<VARIANTS; ++v) {
        mm_pcm1 d;
        uint8_t packet[P1_PACKET];
        if (!init(&d) || !grant_and_spend(&d, packet, v) ||
            (v != OK && v != LAST_IN_WINDOW && d.words[P1_W_N_ARM] != 0)) {
            fprintf(stderr, "variant=%d\n", (int)v);
            return 1;
        }
    }
    puts("PASS: PCM1G1 gated EP0, one start, exact PCM and old-ticket fence (host fake)");
    return 0;
}
