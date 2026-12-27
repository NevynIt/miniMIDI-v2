#ifndef VALUES224_H
#define VALUES224_H
#include "memory.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { VERSION224 = 1, LIMIT224 = 32 };
enum { BOOL224 = 1, CC224, INT224, FIXED224 };
enum { GATE224 = 1, MIDI224, SEMITONE224, MS224, BASIS224, PAN224 };
typedef struct {
  const char *name; // immutable author label, not searched on the render path
  int16_t low, high, initial;
  uint8_t type, unit;
} spec224;
typedef struct {
  uint8_t slot, type, unit;
  int16_t value;
} write224;
typedef struct {
  uint64_t frame;
  uint32_t order, writer;
} stamp224;
typedef struct {
  stamp224 stamp;
  uint32_t schema, revision, count;
  int16_t values[LIMIT224];
} snapshot224;
typedef struct {
  const spec224 *spec;
  mm_cell *cell;
  stamp224 stamp;
  uint32_t schema, count, revision, remote_revision;
} bank224;
typedef enum {
  OK224,
  INVALID224,
  TYPE224,
  RANGE224,
  ORDER224,
  STALE224,
  EXHAUSTED224
} result224;
result224 init224(bank224 *, mm_arena *, const spec224 *, uint32_t count,
                  uint32_t schema);
result224 get224(const bank224 *, unsigned slot, write224 *);
result224 set224(bank224 *, stamp224, const write224 *, unsigned count);
result224 snapshot_get224(const bank224 *, snapshot224 *);
result224 receive224(bank224 *, stamp224, const snapshot224 *);
#ifdef __cplusplus
}
#endif
#endif
