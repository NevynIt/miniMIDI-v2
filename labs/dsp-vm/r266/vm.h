#ifndef MM266_H
#define MM266_H
#include "fw.h"
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { VERSION266 = 1, WORDS266 = 32, EVENTS266 = 4, REGS266 = 12 };
typedef struct {
  uint8_t op, a, b, c;
} word266;
typedef struct {
  uint8_t size, sample, nlit, literal[4];
  word266 code[32];
} program266;
typedef enum {
  PASS266,
  SIZE266,
  OP266,
  ARG266,
  FLOW266,
  READ266,
  FULL266
} error266;
typedef struct {
  unsigned steps[5], max_steps;
} bound266;
typedef struct {
  int16_t gain;
  unsigned steps, count;
  fw_midi out[4];
} vm266;
error266 check266(const program266 *, bound266 *);
// Offline only. Buffers hold 32 samples and must not alias state or bytecode.
bool run266(const program266 *, vm266 *, const fw_block *, const int16_t *,
            int16_t *);
#ifdef __cplusplus
}
#endif
#endif
