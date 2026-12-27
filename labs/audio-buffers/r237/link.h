#ifndef MM_E06_LINK_H
#define MM_E06_LINK_H
#include "clock.h"
#include "memory.h"
#define E06_VERSION 1u
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    uint8_t bytes[32 * 16 * 2];
} e06_wire;
typedef struct {
    uint32_t version, values[2];
    uint8_t count;
    fw_midi midi[4];
} e06_control;
typedef struct {
    e06_control control;
    uint64_t target;
    bool valid;
} e06_cell;
typedef struct {
    mm_track *pcm;
    uint64_t epoch, now;
    uint8_t channel, lead;
    bool active, closed;
    e06_cell pending[4];
} e06_rx;
typedef enum { E06_OK, E06_BAD, E06_LATE, E06_EARLY, E06_DUP, E06_BUSY, E06_GAP } e06_status;
bool e06_encode(e06_wire *, const frame_tick *, uint8_t channel, unsigned lead, const int16_t *,
                const e06_control *);
bool e06_init(e06_rx *, mm_track *, uint8_t channel, unsigned lead);
bool e06_begin(e06_rx *, const frame_tick *);
e06_status e06_receive(e06_rx *, const e06_wire *);
e06_status e06_take(e06_rx *, int16_t *, e06_control *);
#ifdef __cplusplus
}
#endif
#endif
