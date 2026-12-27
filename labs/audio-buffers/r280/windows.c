// Reassemble the receiver-local 32-frame window after removing FIFO lead.
// Offline test only. The physical lane carries one 32-bit word per frame.
#include "link.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
_Alignas(64) static mm_cell pool[8];
int main(void) {
    mm_arena arena;
    mm_track t;
    e06_rx rx;
    frame_source src;
    frame_tick tick;
    assert(mm_init(&arena, pool, 8) && mm_bind(&arena, &t, 8, 2, 0));
    assert(frame_start(&src, 1, 0, 48000) && e06_init(&rx, &t, 7, 0));
    for (unsigned i = 0; i < 64; i++) {
        int16_t pcm[32], out[32];
        for (unsigned j = 0; j < 32; j++)
            assert(scanf("%hd", &pcm[j]) == 1);
        e06_wire w;
        e06_control c = {0}, result;
        assert(frame_next(&src, &tick) && e06_begin(&rx, &tick));
        assert(e06_encode(&w, &tick, 7, 0, pcm, &c));
        assert(e06_receive(&rx, &w) == E06_OK && e06_take(&rx, out, &result) == E06_OK);
        assert(!memcmp(pcm, out, sizeof pcm));
    }
    puts("PASS 64 captured PCM windows through R237 local replay");
}
