#ifndef MM_METER231_H
#define MM_METER231_H
#include "memory.h"
#include "numeric208.h"
#if FW_FRAMES != 32 || MM_MEMORY_VERSION != 1 || MM208_VERSION != 1
#error Requires R207 and R208 v1
#endif
#ifdef __cplusplus
extern "C" {
#endif
enum { METER_VERSION = 1, METER_N = 128, METER_BINS = 65, METER_SLICE = 16 };
typedef struct {
  uint32_t phase, step, delta;
  int16_t impulse;
} meter_source;
typedef struct {
  uint32_t peak, rms, rails;
} meter_level;
typedef struct {
  mm_cell *window;
  const uint32_t *wave;
  uint32_t power[METER_BINS];
  unsigned blocks, bin, index;
  int32_t re, im;
} meter;
typedef enum { METER_FILL, METER_FROZEN, METER_MORE, METER_READY } meter_status;
/* Serialized owner. Table and reserved cells live until teardown. */
bool meter_init(meter *, mm_arena *, const uint32_t wave[256]);
void meter_generate(meter_source *, const uint32_t wave[256], mm_cell *);
meter_status meter_pb(meter *, const mm_cell *, meter_level *);
meter_status meter_rr(meter *);
bool meter_rearm(meter *);
#ifdef __cplusplus
}
#endif
#endif
