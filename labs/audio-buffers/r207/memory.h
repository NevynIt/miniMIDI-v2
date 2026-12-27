#ifndef MM_MEMORY_H
#define MM_MEMORY_H
#include "fw.h"
#include <stdbool.h>
#define MM_MEMORY_VERSION 1u
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    int16_t pcm[FW_FRAMES];
} mm_cell;
typedef struct {
    mm_cell *base;
    uint32_t capacity, used;
} mm_arena;
/* Caller owns all storage. Never copy a live track or lease. */
typedef struct {
    mm_cell *base;
    uint32_t mask, future, gate;
    uint64_t block;
} mm_track;
typedef struct {
    mm_track *track;
    uint64_t block;
} mm_read;
typedef struct {
    mm_track *track;
    uint64_t block;
} mm_write;

/* Setup only. Supply a 64-byte aligned array. Successful reservations are zeroed. */
bool mm_init(mm_arena *, mm_cell *, uint32_t capacity);
mm_cell *mm_reserve(mm_arena *, uint32_t cells);
bool mm_bind(mm_arena *, mm_track *, uint32_t cells, uint32_t future, uint64_t block);
/* Zero-initialize leases. Busy returns false without waiting. Retire once.
   Pointers borrowed until release/publish. Deltas wrap inside the track. */
bool mm_reader(mm_track *, mm_read *);
const int16_t *mm_input(const mm_read *, int32_t delta);
void mm_release(mm_read *);
bool mm_writer(mm_track *, mm_write *);
int16_t *mm_output(const mm_write *, int32_t delta);
void mm_publish(mm_write *);
/* Exclusive scheduler operation. Before processing, advance to absolute block. */
bool mm_advance(mm_track *, uint64_t block);
#ifdef __cplusplus
}
#endif
#endif
