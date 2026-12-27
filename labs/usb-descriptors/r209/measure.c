#define _POSIX_C_SOURCE 200809L
#include "mm_comm.h"
#include <assert.h>
#include <stdio.h>
#include <time.h>
static uint64_t now(void) {
    struct timespec t;
    assert(!clock_gettime(CLOCK_MONOTONIC, &t));
    return t.tv_sec * 1000000000ULL + t.tv_nsec;
}
int main(void) {
    mc_link l = {0};
    mc_session s = {7, 1};
    mc_reset(&l, s);
    mc_packet p[MC_EVENTS];
    for (unsigned i = 0; i < MC_EVENTS; i++)
        p[i] = (mc_packet){(i << 4) | 9, 144, 62, 81};
    mc_window w;
    mc_frame b;
    mc_lines a = {0};
    uint8_t line[MC_BYTES];
    for (unsigned i = 0; i < 64; i++)
        line[i] = i == 63 ? 10 : 65;
    uint64_t max = 0, total = 0;
    for (unsigned i = 0; i < 100000; i++) {
        fw_clock c = {i * 32, 48000, 32};
        uint32_t n;
        uint64_t start = now();
        assert(mc_usb_rx(&l, s, c, p, 16) == MC_OK);
        assert(mc_get_midi(&l, s, MC_RX, &w) == MC_OK);
        assert(mc_put_midi(&l, s, MC_TX, &w) == MC_OK);
        assert(mc_usb_tx(&l, s, p, 16, &c, &n) == MC_OK);
        assert(mc_feed(&l, s, &a, line, 64, &n) == MC_OK);
        assert(mc_get_bytes(&l, s, MC_RX, &b) == MC_OK);
        assert(mc_put_bytes(&l, s, MC_TX, &b) == MC_OK);
        assert(mc_get_bytes(&l, s, MC_TX, &b) == MC_OK);
        uint64_t elapsed = now() - start;
        if (elapsed > max)
            max = elapsed;
        total += elapsed;
    }
    printf("Observed host 100000 full 16-event + 64-byte echo pairs, monotonic ns mean %llu max %llu (not "
           "WCET)\n",
           (unsigned long long)(total / 100000), (unsigned long long)max);
}
