#include "audio.h"
#include <stdio.h>
#include <assert.h>
_Alignas(64) static mm_cell pool[16];
int main(void) {
    for (unsigned lead = 1; lead <= 2; lead++) {
        mm_arena arena;
        mm_track a, b;
        audio_pair pair;
        frame_source src;
        assert(mm_init(&arena, pool, 16) && mm_bind(&arena, &a, 8, 2, 0) && mm_bind(&arena, &b, 8, 2, 0));
        assert(audio_bind(&pair.left, &a, lead) && audio_bind(&pair.right, &b, lead) &&
               frame_start(&src, 1, 0, 48000));
        for (unsigned block = 0; block < 1024; block++) {
            int16_t l[32], r[32], out[64];
            frame_tick t;
            audio_result rc[2];
            for (int i = 0; i < 32; i++) {
                unsigned f = block * 32 + i;
                l[i] = f + 1;
                r[i] = 0xa55a + 73 * f;
            }
            assert(frame_next(&src, &t) && audio_begin(&pair.left, &t) && audio_begin(&pair.right, &t));
            assert(audio_put(&pair.left, l) == AUDIO_OK && audio_put(&pair.right, r) == AUDIO_OK &&
                   audio_pull(&pair, out, rc));
            assert(rc[0] == rc[1] && rc[0] == (block < lead ? AUDIO_PRIME : AUDIO_OK));
            if (block < 8)
                for (unsigned j = 0; j < 64; j++)
                    printf("%d\n", out[j ^ 1]);
        }
    }
}
