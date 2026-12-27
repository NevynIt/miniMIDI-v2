#include "memory.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
// Replay the checked Pulse sink into an R207 PCM16 window at +2.
_Alignas(64) static mm_cell pool[8];
int main(void) {
    mm_arena a;
    mm_track t;
    assert(mm_init(&a, pool, 8) && mm_bind(&a, &t, 8, 2, 0));
    for (unsigned i = 0; i < 32; i++) {
        mm_write w = {0};
        assert(mm_advance(&t, i) && mm_writer(&t, &w));
        int16_t *p = mm_output(&w, 2);
        for (int j = 0; j < 32; j++)
            p[j] = j < 16 ? 0 : 3000;
        mm_publish(&w);
        mm_read r = {0};
        assert(mm_reader(&t, &r));
        for (int j = 0; j < 32; j++)
            assert(mm_input(&r, 0)[j] == (i < 2 || j < 16 ? 0 : 3000));
        mm_release(&r);
    }
    puts("PASS R207 expected Pulse sink +2 wrap (offline)");
}
