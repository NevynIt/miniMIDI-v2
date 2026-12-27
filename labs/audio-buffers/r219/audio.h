#ifndef MM_HAL_AUDIO_H
#define MM_HAL_AUDIO_H
#include "clock.h"
#include "memory.h"
#define HAL_AUDIO_VERSION 1u
#ifdef __cplusplus
extern "C" {
#endif
/* Single scheduler owner per endpoint. Use distinct fresh tracks. */
typedef struct {
    mm_track *track;
    uint64_t epoch, now, first;
    uint32_t rate, lead, ready;
    bool started, taken;
} audio_lane;
typedef struct {
    audio_lane left, right;
} audio_pair;
typedef enum { AUDIO_OK, AUDIO_PRIME, AUDIO_MISS, AUDIO_BUSY, AUDIO_INVALID } audio_result;
bool audio_bind(audio_lane *, mm_track *, unsigned lead);
bool audio_begin(audio_lane *, const frame_tick *);
/* Exactly 32 mono samples. Publish now+lead once, consume now once. */
audio_result audio_put(audio_lane *, const int16_t *);
audio_result audio_get(audio_lane *, int16_t *);
/* Synthetic DMA pull. Independent outcomes, 64 samples in LR order. */
bool audio_pull(audio_pair *, int16_t *, audio_result result[2]);
#ifdef __cplusplus
}
#endif
#endif
