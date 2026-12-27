#include "mm_comm.h"
#include "cases.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <time.h>
static mc_link link;
static const mc_session key = {7, 1};
static uint32_t pb(void* s, const fw_block* b) {
    mc_packet packet[FW_EVENT_CAP];
    for (unsigned i = 0; i < b->count; i++) {
        fw_midi m = b->events[i];
        packet[i] = (mc_packet){(i % 2 << 4) | (m.status >> 4), m.status, m.a, m.b};
    }
    assert(mc_usb_rx(s, key, b->clock, packet, b->count) == MC_OK);
    return b->count;
}
static uint32_t call(void* s, uint32_t n) {
    mc_window w;
    assert(mc_get_midi(s, key, MC_RX, &w) == MC_OK && w.count == n);
    assert(mc_put_midi(s, key, MC_TX, &w) == MC_OK);
    return n;
}
static uint32_t rr(void* s, const fw_clock* c) {
    mc_packet packet[FW_EVENT_CAP];
    fw_clock out;
    uint32_t n;
    assert(mc_usb_tx(s, key, packet, FW_EVENT_CAP, &out, &n) == MC_OK);
    assert(out.first == c->first && out.frames == 32 && out.rate == c->rate);
    unsigned k = 0;
    for (unsigned i = 0; i < cases[0].count; i++) {
        const fw_stimulus* e = cases[0].input + i;
        if (e->frame / 32 != c->first / 32)
            continue;
        mc_packet p = packet[k];
        assert(p.header == ((k % 2 << 4) | (e->bytes.status >> 4)) && p.status == e->bytes.status &&
               p.a == e->bytes.a && p.b == e->bytes.b);
        k++;
    }
    assert(n == k);
    return n;
}
static void midi(void) {
    mc_reset(&link, key);
    fw_entries entries = {FW_VERSION, pb, rr, call};
    fw_row rows[FW_BLOCK_CAP];
    assert(fw_run(&entries, &link, cases, rows) == FW_OK);
    assert(rows[0].rr == 2 && rows[1].rr == 2 && rows[2].rr == 0);
    mc_reset(&link, key);
    fw_clock clock = {0, 44100, 32};
    mc_packet p[MC_EVENTS], out[MC_EVENTS];
    for (unsigned i = 0; i < MC_EVENTS; i++)
        p[i] = (mc_packet){i * 16 + 9, 144, 62, 81 - i};
    p[14] = (mc_packet){0xef, 248, 0, 0};
    p[15] = (mc_packet){0xfc, 192, 42, 0};
    assert(mc_usb_rx(&link, key, clock, p, 17) == MC_INVALID);
    p[15].b = 1;
    assert(mc_usb_rx(&link, key, clock, p, 16) == MC_INVALID);
    p[15].b = 0;
    p[0].header = 8;
    assert(mc_usb_rx(&link, key, clock, p, 16) == MC_INVALID);
    p[0].header = 9;
    mc_window w = {0};
    assert(mc_get_midi(&link, key, MC_RX, &w) == MC_EMPTY);
    clock.first = 31;
    assert(mc_usb_rx(&link, key, clock, p, 16) == MC_INVALID);
    clock.first = UINT64_MAX - 31;
    assert(mc_usb_rx(&link, key, clock, p, 16) == MC_INVALID);
    for (unsigned i = 0; i < 4; i++) {
        clock.first = 0xffffffe0ULL + 32 * i;
        assert(mc_usb_rx(&link, key, clock, p, 16) == MC_OK);
        assert(mc_usb_rx(&link, key, clock, p, 16) == MC_ORDER);
    }
    clock.first += 32;
    assert(mc_usb_rx(&link, key, clock, p, 16) == MC_BUSY);
    for (unsigned i = 0; i < 5; i++) {
        assert(mc_get_midi(&link, key, MC_RX, &w) == MC_OK && w.count == 16);
        assert(w.clock.first == 0xffffffe0ULL + 32 * i);
        if (!i)
            assert(mc_usb_rx(&link, key, clock, p, 16) == MC_OK);
        assert(mc_put_midi(&link, key, MC_TX, &w) == MC_OK);
        uint32_t n = 77;
        fw_clock c = {0};
        out[0].header = 42;
        assert(mc_usb_tx(&link, key, out, 15, &c, &n) == MC_BUSY && n == 77 && !c.first &&
               out[0].header == 42);
        assert(mc_usb_tx(&link, key, out, 16, &c, &n) == MC_OK && n == 16 && c.first == w.clock.first);
        assert(!memcmp(p, out, sizeof p));
    }
    clock.first += 32;
    clock.rate = 48000;
    assert(mc_usb_rx(&link, key, clock, p, 1) == MC_ORDER);
    assert(mc_get_midi(&link, (mc_session){8, 1}, MC_RX, &w) == MC_DOWN);
    puts("PASS R204 PB/call/RR 0,31,32,63 + empty. USB x16, cable order, realtime, 32-bit rollover, CIN, "
         "size, clock, BUSY/retry");
}
static void serial(void) {
    mc_reset(&link, key);
    mc_frame b = {64, {0}}, out;
    for (unsigned i = 0; i < 64; i++)
        b.data[i] = i;
    mc_lines a = {0};
    uint32_t n;
    assert(mc_feed(&link, key, &a, (const uint8_t*)"a\r", 2, &n) == MC_OK && n == 2);
    assert(mc_get_bytes(&link, key, MC_RX, &out) == MC_EMPTY);
    assert(mc_feed(&link, key, &a, (const uint8_t*)"\nb\n\nX\0\nY\n", 9, &n) == MC_BUSY && n == 8);
    assert(mc_get_bytes(&link, key, MC_RX, &out) == MC_OK && out.size == 3 && !memcmp(out.data, "a\r\n", 3));
    assert(mc_feed(&link, key, &a, (const uint8_t*)"\n", 1, &n) == MC_OK && n == 1);
    for (unsigned i = 0; i < 4; i++) {
        assert(mc_get_bytes(&link, key, MC_RX, &out) == MC_OK);
        assert(out.data[0] == (uint8_t) "b\nXY"[i] && out.data[out.size - 1] == 10);
        if (i == 2)
            assert(out.size == 3 && out.data[1] == 0);
        b.data[0] = i;
        assert(mc_put_bytes(&link, key, MC_TX, &b) == MC_OK);
    }
    assert(mc_put_bytes(&link, key, MC_TX, &b) == MC_BUSY);
    for (unsigned i = 0; i < 4; i++)
        assert(mc_get_bytes(&link, key, MC_TX, &out) == MC_OK && out.size == 64 && out.data[0] == i &&
               out.data[63] == 63);
    b.size = 65;
    assert(mc_put_bytes(&link, key, MC_TX, &b) == MC_INVALID);
    memset(b.data, 'x', 64);
    assert(mc_feed(&link, key, &a, b.data, 64, &n) == MC_OVERFLOW && n == 64);
    assert(mc_feed(&link, key, &a, (const uint8_t*)"xx\nok\n", 6, &n) == MC_OK && n == 6);
    assert(mc_get_bytes(&link, key, MC_RX, &out) == MC_OK && out.size == 3 && !memcmp(out.data, "ok\n", 3));
    b.data[63] = 10;
    assert(mc_feed(&link, key, &a, b.data, 64, &n) == MC_OK && n == 64);
    assert(mc_feed(&link, key, &a, b.data, 10, &n) == MC_OK);
    b.size = 64;
    assert(mc_put_bytes(&link, key, MC_TX, &b) == MC_OK);
    mc_window w = {.clock = {0, 48000, 32}};
    for (unsigned i = 0; i < 2; i++)
        assert(mc_put_midi(&link, key, i, &w) == MC_OK);
    mc_reset(&link, (mc_session){0});
    assert(mc_get_bytes(&link, key, MC_TX, &out) == MC_DOWN);
    mc_session fresh = {7, 2};
    mc_reset(&link, fresh);
    assert(mc_put_bytes(&link, key, MC_TX, &b) == MC_DOWN);
    for (unsigned i = 0; i < 2; i++) {
        assert(mc_get_bytes(&link, fresh, i, &out) == MC_EMPTY);
        assert(mc_get_midi(&link, fresh, i, &w) == MC_EMPTY);
    }
    assert(mc_feed(&link, fresh, &a, b.data + 63, 1, &n) == MC_OK);
    assert(mc_get_bytes(&link, fresh, MC_RX, &out) == MC_OK && out.size == 1 && out.data[0] == 10);
    puts("PASS split, CRLF, NUL, empty LF, 64B, full RX retry, TX response copy, overflow resync, 4-queue "
         "detach and stale generation");
}
#define N 100000u
static void* produce(void* unused) {
    (void)unused;
    mc_window w = {.clock = {0, 48000, 32}, .count = 1, .event = {{2, {144, 62, 1}}}};
    for (unsigned i = 0; i < N; i++) {
        w.clock.first = 32 * i;
        w.event[0].data.b = i % 128;
        mc_result r;
        do {
            r = mc_put_midi(&link, key, MC_RX, &w);
        } while (r == MC_BUSY);
        assert(r == MC_OK);
    }
    return NULL;
}
static void parallel(void) {
    mc_reset(&link, key);
    link.midi[0].cursor = (mc_cursor){UINT32_MAX - 1, UINT32_MAX - 1};
    pthread_t t;
    assert(!pthread_create(&t, NULL, produce, NULL));
    for (unsigned i = 0; i < N; i++) {
        mc_window w;
        mc_result r;
        do {
            r = mc_get_midi(&link, key, MC_RX, &w);
        } while (r == MC_EMPTY);
        assert(r == MC_OK && w.clock.first == 32 * i && w.event[0].data.b == i % 128);
    }
    assert(!pthread_join(t, NULL));
    puts("PASS SPSC 100000 windows crossing UINT32_MAX cursors");
}
int main(void) {
    midi();
    serial();
    parallel();
    printf("sizeof link %zu, window %zu, event %zu, frame %zu, lines %zu\n", sizeof(link), sizeof(mc_window),
           sizeof(mc_event), sizeof(mc_frame), sizeof(mc_lines));
}
