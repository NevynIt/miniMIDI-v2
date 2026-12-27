#include "memory.h"
// Physical slots in address order. Observe sample 31 of every cell.
_Alignas(64) static mm_cell pool[8];
int rows[10][9];
int replay(void) {
    mm_arena a;
    mm_track t;
    if (!mm_init(&a, pool, 8) || !mm_bind(&a, &t, 8, 3, 6))
        return 1;
    for (int i = 0; i < 10; i++) {
        if (!mm_advance(&t, 6 + i))
            return 2;
        if (i == 0 || i == 4) {
            mm_write w = {0};
            if (!mm_writer(&t, &w))
                return 3;
            if (i == 0)
                for (int j = 0; j < 8; j++)
                    mm_output(&w, j - 6)[31] = 100 + j;
            if (i == 0)
                mm_output(&w, 3)[31] = 12000;
            else
                mm_output(&w, -1)[31] = -6000;
            mm_publish(&w);
        }
        mm_read r = {0};
        if (!mm_reader(&t, &r))
            return 4;
        rows[i][0] = (int)r.block;
        for (int j = 0; j < 8; j++)
            rows[i][1 + j] = mm_input(&r, j - (int)r.block)[31];
        mm_release(&r);
    }
    return 0;
}
#ifndef __wasm__
#include <stdio.h>
int main(void) {
    int rc = replay();
    if (rc)
        return rc;
    for (int i = 0; i < 10; i++)
        for (int j = 0; j < 9; j++)
            printf("%d%c", rows[i][j], j == 8 ? '\n' : ',');
}
#endif
