#include "host277.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "rack.inc"
static const struct {
    unsigned take, us;
    mc_packet p;
} events[] = {
#include "events.inc"
};
#define N(a) (sizeof(a) / sizeof((a)[0]))
static host277 h;
static fw_clock clk = {0, 48000, 32};
static void admission(void) {
    rack277 r = fixture;
    r.cc = false;
    assert(!mount277(&h, r));
    r = fixture;
    r.vbus = false;
    assert(!mount277(&h, r));
    r = fixture;
    r.role = false;
    assert(!mount277(&h, r));
    r = fixture;
    r.topology = false;
    assert(!mount277(&h, r));
    r = fixture;
    r.midi3 = 0;
    assert(!mount277(&h, r));
    r = fixture;
    r.cables_in = 1;
    assert(!mount277(&h, r));
    assert(!read277(&h, 0) && mount277(&h, fixture) && !mount277(&h, fixture));
    mc_packet p[16];
    for (unsigned i = 0; i < 16; i++)
        p[i] = events[i].p;
    assert(receive277(&h, h.epoch, clk, p, 17) == MC_INVALID);
    p[15].header = 0x29;
    assert(receive277(&h, h.epoch, clk, p, 16) == MC_INVALID);
    p[15] = events[15].p;
    for (unsigned i = 0; i < 4; i++) {
        assert(receive277(&h, h.epoch, clk, p, 16) == MC_OK);
        if (!i)
            assert(receive277(&h, h.epoch, clk, p, 16) == MC_ORDER);
        clk.first += 32;
    }
    assert(receive277(&h, h.epoch, clk, p, 16) == MC_BUSY);
    mc_window w;
    assert(mc_get_midi(&h.link, h.link.session, MC_RX, &w) == MC_OK && w.count == 16);
    assert(receive277(&h, h.epoch, clk, p, 16) == MC_OK);
    for (unsigned i = 0; i < N(cuts); i++) {
        uint32_t old = h.epoch;
        uint64_t t = read277(&h, 0);
        assert(t);
        detach277(&h);
        assert(!read277(&h, cuts[i] - 1) && mount277(&h, fixture));
        assert(receive277(&h, old, clk, p, 1) == MC_DOWN);
        assert(mc_get_midi(&h.link, h.link.session, MC_RX, &w) == MC_EMPTY);
        assert(read277(&h, cuts[i]) && !finish277(&h, t, cuts[i] + 1, 2048, false));
        assert(finish277(&h, h.ticket, cuts[i] + 2, 2048, false));
        assert(receive277(&h, h.epoch, clk, p, 1) == MC_OK);
        printf("C replay · session %u → %u · stale packet refused · old queue empty · new packet accepted\n",
               old, h.epoch);
    }
    detach277(&h);
}
static void storage(void) {
    assert(mount277(&h, fixture));
    for (unsigned i = 0; i < N(reads); i++) {
        uint64_t t = read277(&h, 1);
        assert(t && !read277(&h, 1) && finish277(&h, t, 1 + reads[i], 2048, false));
    }
    uint64_t t = read277(&h, 100);
    assert(!poll277(&h, 40099) && poll277(&h, 40100));
    assert(!finish277(&h, t, 40100, 2048, false) && !recovered277(&h, t - 1) && recovered277(&h, t));
    t = read277(&h, 41000);
    assert(!finish277(&h, t, 42000, 511, false) && recovered277(&h, t));
    detach277(&h);
}
_Alignas(64) static mm_cell pool[16];
static unsigned replay(unsigned take) {
    assert(mount277(&h, fixture));
    mm_arena arena;
    mm_track a, b;
    audio_pair pair;
    frame_source src;
    frame_tick tick;
    assert(mm_init(&arena, pool, 16) && mm_bind(&arena, &a, 8, 2, 0) && mm_bind(&arena, &b, 8, 2, 0));
    assert(audio_bind(&pair.left, &a, 0) && audio_bind(&pair.right, &b, 0) &&
           frame_start(&src, h.epoch, 0, 48000));
    unsigned i = take * 192, limit = i + 192, blocks = 0;
    uint64_t t = read277(&h, 0);
    assert(t && !finish277(&h, t, 0, 0, true));
    while (i < limit) {
        assert(blocks < 24000 && frame_next(&src, &tick));
        assert(!read277(&h, blocks * 2000ull / 3));
        int16_t l[32] = {blocks}, r[32] = {-(int)blocks}, lr[64];
        audio_result status[2];
        assert(audio_begin(&pair.left, &tick) && audio_begin(&pair.right, &tick));
        assert(audio_put(&pair.left, l) == AUDIO_OK && audio_put(&pair.right, r) == AUDIO_OK);
        assert(!pull277(&h, h.epoch - 1, &pair, lr, status));
        assert(pull277(&h, h.epoch, &pair, lr, status) && status[0] == AUDIO_OK && status[1] == AUDIO_OK);
        assert(lr[0] == l[0] && lr[1] == r[0]);
        mc_packet packets[16], echo[16];
        unsigned n = 0;
        while (i < limit && events[i].us * 3 / 2000 == blocks) {
            assert(events[i].take == take && n < 16);
            packets[n++] = events[i++].p;
        }
        if (n) {
            mc_window w;
            fw_clock back;
            uint32_t count;
            assert(receive277(&h, h.epoch, tick.block, packets, n) == MC_OK);
            assert(mc_get_midi(&h.link, h.link.session, MC_RX, &w) == MC_OK);
            assert(mc_put_midi(&h.link, h.link.session, MC_TX, &w) == MC_OK);
            assert(mc_usb_tx(&h.link, h.link.session, echo, n - 1, &back, &count) == MC_BUSY);
            assert(mc_usb_tx(&h.link, h.link.session, echo, n, &back, &count) == MC_OK);
            assert(count == n && back.first == tick.block.first && !memcmp(packets, echo, n * sizeof(*echo)));
        }
        blocks++;
    }
    assert(recovered277(&h, t));
    uint64_t now = blocks * 2000ull / 3;
    t = read277(&h, now);
    assert(t && finish277(&h, t, now + 6018, 2048, false));
    detach277(&h);
    return blocks;
}
int main(void) {
    admission();
    storage();
    unsigned total = 0;
    for (unsigned i = 0; i < 6; i++)
        total += replay(i);
    printf("PASS guards, queue 4 x 16, %zu reconnects, %zu read maxima, timeout, short, STALL injection, %zu "
           "ordered packets, %u stereo blocks, host=%zu B native\n",
           N(cuts), N(reads), N(events), total, sizeof h);
}
