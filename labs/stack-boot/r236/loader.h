#ifndef MM_LOAD236_H
#define MM_LOAD236_H
#include "memory.h"
#if FW_VERSION != 1 || FW_FRAMES != 32 || MM_MEMORY_VERSION != 1
#error incompatible contract
#endif
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
  uint32_t address, size;
} span236;
/* Fixed Pulse v1 order: text, envelope, wave, data, port, BSS, state, A, B,
 * optional table */
typedef struct {
  uint32_t version, cpu, base, size, context, init, pb, stop, bind;
  span236 section[10];
  uint8_t bytes[1024]; /* relative to base */
} plan236;
typedef enum {
  EMPTY236,
  BOUND236,
  INIT236,
  CONNECTED236,
  LIVE236,
  STOPPED236
} phase236;
typedef enum {
  OK236,
  ABI236,
  RANGE236,
  OVERLAP236,
  ORDER236,
  SPACE236
} result236;
typedef struct {
  const plan236 *plan;
  uint8_t *ram;
  phase236 phase;
} instance236;
result236 prepare236(instance236 *, const plan236 *, mm_arena *,
                     uint32_t target, uint32_t cpu);
result236 advance236(instance236 *, phase236);
result236 route236(instance236 *, unsigned sink);
uint32_t run236(instance236 *, const fw_block *);
#ifdef __cplusplus
}
#endif
#endif
