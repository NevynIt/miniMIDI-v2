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
_Alignas(64) static mm_cell pool[16];
int replay(void) {
    for (int mode = 0; mode < 3; mode++) {
        mm_arena arena;
        mm_track a, b;
        audio_pair p;
        frame_source src;
        frame_tick tick;
        int lead = mode ? 2 : 0;
        CHECK(mm_init(&arena, pool, 16) && mm_bind(&arena, &a, 8, 2, 0) && mm_bind(&arena, &b, 8, 2, 0));
        CHECK(!audio_bind(&p.left, &a, 3) && audio_bind(&p.left, &a, lead) && audio_bind(&p.right, &b, lead));
        CHECK(frame_start(&src, 1, 6 * 32, 48000));
        for (int k = 0; k < 20; k++) {
            CHECK(frame_next(&src, &tick) && audio_begin(&p.left, &tick));
            int16_t ramp[32], pulse[32] = {0}, lr[64];
            audio_result result[2];
            CHECK(!audio_begin(&p.left, &tick) && !audio_pull(&p, lr, result));
            CHECK(audio_begin(&p.right, &tick));
            for (int i = 0; i < 32; i++)
                ramp[i] = -32768 + 100 * (32 * k + i);
            pulse[k % 2 ? 31 : 0] = 32767;
            mm_read hold = {0};
            if (mode == 2 && k == 8) {
                CHECK(mm_reader(&a, &hold) && audio_put(&p.left, ramp) == AUDIO_BUSY);
            } else
                CHECK(audio_put(&p.left, ramp) == AUDIO_OK && audio_put(&p.left, ramp) == AUDIO_INVALID);
            if (!(mode == 2 && k == 11))
                CHECK(audio_put(&p.right, pulse) == AUDIO_OK);
            if (hold.track)
                mm_release(&hold);
            CHECK(audio_pull(&p, lr, result) && !audio_pull(&p, lr, result));
            int j = k - lead;
            int left = j < 0 ? AUDIO_PRIME : mode == 2 && j == 8 ? AUDIO_MISS : AUDIO_OK;
            int right = j < 0 ? AUDIO_PRIME : mode == 2 && j == 11 ? AUDIO_MISS : AUDIO_OK;
            CHECK((int)result[0] == left && (int)result[1] == right);
            for (int i = 0; i < 32; i++) {
                CHECK(lr[i * 2] == (left ? 0 : (j * 3200 - 32768 + i * 100)));
                CHECK(lr[i * 2 + 1] == (!right && i == 31 * (j % 2) ? 32767 : 0));
            }
            emit(mode, k, left, right, lr[0], lr[62], lr[1] + lr[63]);
        }
    }
    // A held writer costs one sink turn. Neither old nor skipped data replays.
    mm_arena arena;
    mm_track t;
    audio_lane lane;
    frame_source src;
    frame_tick tick;
    mm_write lock = {0};
    int16_t mono[32] = {123};
    CHECK(mm_init(&arena, pool, 16) && mm_bind(&arena, &t, 8, 2, 0));
    CHECK(audio_bind(&lane, &t, 0) && frame_start(&src, 2, 0, 44100));
    CHECK(frame_next(&src, &tick) && audio_begin(&lane, &tick) && audio_put(&lane, mono) == AUDIO_OK);
    CHECK(mm_writer(&t, &lock) && audio_get(&lane, mono) == AUDIO_BUSY);
    for (int i = 0; i < 32; i++)
        CHECK(!mono[i]);
    CHECK(audio_put(&lane, mono) == AUDIO_INVALID);
    mm_publish(&lock);
    CHECK(frame_next(&src, &tick) && audio_begin(&lane, &tick));
    mono[0] = -123;
    CHECK(audio_put(&lane, mono) == AUDIO_OK);
    CHECK(frame_start(&src, 3, 33 * 32, 44100) && frame_next(&src, &tick) && !audio_begin(&lane, &tick));
    CHECK(frame_start(&src, 2, 33 * 32, 44100) && frame_next(&src, &tick) && audio_begin(&lane, &tick));
    CHECK(audio_get(&lane, mono) == AUDIO_MISS && !mono[0]);
    return 0;
}
