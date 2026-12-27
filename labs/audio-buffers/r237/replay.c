#include "audio.h"
#ifdef __wasm__
extern void emit(int, int, int, int, int, int, int);
#else
#include <stdio.h>
#define emit(a, b, c, d, e, f, g) printf("%d,%d,%d,%d,%d,%d,%d\n", a, b, c, d, e, f, g)
#define replay main
#endif
#define CHECK(x)                                                                                             \
    do {                                                                                                     \
        if (!(x))                                                                                            \
            return __LINE__;                                                                                 \
    } while (0)
_Alignas(64) static mm_cell pool[24];
#include "link.h"
static e06_wire packets[16];
int replay(void) {
    for (int mode = 0; mode < 2; mode++) {
        mm_arena arena;
        mm_track remote, local, sink;
        e06_rx rx, tx;
        audio_lane lane;
        frame_source src;
        frame_tick tick;
        const uint64_t base = UINT64_C(4294967294);
        CHECK(mm_init(&arena, pool, 24) && mm_bind(&arena, &remote, 8, 3, base) &&
              mm_bind(&arena, &local, 8, 3, base) && mm_bind(&arena, &sink, 8, 2, base));
        CHECK(e06_init(&rx, &remote, 7, 2) && e06_init(&tx, &local, 7, 2) && audio_bind(&lane, &sink, 0));
        CHECK(frame_start(&src, UINT64_C(0x123456789), base * 32, 48000));
        for (int i = 0; i < 16; i++) {
            CHECK(frame_next(&src, &tick));
            int16_t pcm[32];
            for (int j = 0; j < 32; j++)
                pcm[j] = -32768 + 128 * (32 * i + j);
            e06_control c = {i + 1, {100 + i, ~(unsigned)i}, 2, {{144, 60 + i, 90}, {176, 1, i}}};
            CHECK(e06_encode(&packets[i], &tick, 7, 2, pcm, &c));
            CHECK(packets[i].bytes[4] == (uint8_t)(128 + 16 * i) && packets[i].bytes[20] == 2);
        }
        CHECK(frame_start(&src, UINT64_C(0x123456789), base * 32, 48000));
        int arrivals[16] = {0}, results[18][4];
        for (int k = 0; k < 18; k++) {
            CHECK(frame_next(&src, &tick) && e06_begin(&rx, &tick) && e06_begin(&tx, &tick) &&
                  audio_begin(&lane, &tick));
            if (!k) {
                e06_wire bad = packets[0];
                bad.bytes[32] ^= 1;
                CHECK(e06_receive(&rx, &bad) == E06_BAD);
                bad = packets[0];
                bad.bytes[64] ^= 1;
                CHECK(e06_receive(&rx, &bad) == E06_BAD);
                bad = packets[0];
                bad.bytes[20] = 5;
                CHECK(e06_receive(&rx, &bad) == E06_BAD);
                CHECK(e06_receive(&rx, &packets[2]) == E06_EARLY);
                mm_read lock = {0};
                CHECK(mm_reader(&remote, &lock) && e06_receive(&rx, &packets[0]) == E06_BUSY);
                mm_release(&lock);
            }
            if (k < 16)
                CHECK(e06_receive(&tx, &packets[k]) == E06_OK);
            for (int i = 0; i < 16; i++) {
                int delay = mode ? (i == 4 ? -1 : i == 7 ? 2 : i == 10 ? 3 : 0) : 0;
                if (k != i + delay)
                    continue;
                arrivals[i] = k;
                if (delay > 2) {
                    CHECK(e06_receive(&rx, &packets[i]) == E06_LATE);
                    continue;
                }
                CHECK(e06_receive(&rx, &packets[i]) == E06_OK && e06_receive(&rx, &packets[i]) == E06_DUP);
                mm_read view = {0};
                CHECK(mm_reader(&remote, &view));
                CHECK(mm_input(&view, i + 2 - k)[0] == -32768 + 4096 * i);
                mm_release(&view);
            }
            int16_t p[32], q[32], out[32];
            e06_control c, d;
            int j = k - 2;
            bool gap = j < 0 || (mode && j == 10);
            CHECK(e06_take(&tx, q, &d) == (j < 0 ? E06_GAP : E06_OK));
            CHECK(e06_take(&rx, p, &c) == (gap ? E06_GAP : E06_OK));
            if (j >= 0) {
                CHECK(e06_receive(&rx, &packets[j]) == E06_LATE);
                CHECK(d.version == (unsigned)j + 1 && q[0] == -32768 + j * 4096);
            }
            CHECK(audio_put(&lane, p) == AUDIO_OK && audio_get(&lane, out) == AUDIO_OK);
            for (int s = 0; s < 32; s++)
                CHECK(out[s] == (gap ? 0 : -32768 + 4096 * j + 128 * s));
            if (gap)
                CHECK(!c.count && !c.version && !c.values[0] && !c.values[1]);
            else
                CHECK(c.count == 2 && c.midi[0].status == 144 && c.midi[0].a == 60 + j && c.midi[0].b == 90 &&
                      c.midi[1].status == 176 && c.midi[1].a == 1 && c.midi[1].b == j &&
                      c.version == d.version && c.values[0] == (unsigned)(100 + j) &&
                      c.values[1] == ~(unsigned)j);
            results[k][0] = out[0];
            results[k][1] = c.midi[0].a;
            results[k][2] = c.values[0];
            results[k][3] = c.version;
        }
        for (int k = 0; k < 18; k++) {
            emit(mode, k, k < 2 ? -1 : arrivals[k - 2], results[k][0], results[k][1], results[k][2],
                 results[k][3]);
        }
    }
    return 0;
}
