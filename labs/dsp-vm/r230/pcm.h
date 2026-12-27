#ifndef PCM230_H
#define PCM230_H
#include "memory.h"
#ifdef __cplusplus
extern "C" {
#endif
enum {
  PCM230_VERSION = 1,
  LEFT230 = 0,
  RIGHT230 = 1,
  FOLD230 = 2,
  ONE230 = 65536
};
typedef struct {
  const uint8_t *data;
  uint32_t bytes, frames;
  uint8_t width, channels, select;
} view230;
typedef struct {
  view230 src;
  uint32_t pos, frac, step, loop_start, loop_end;
  int16_t *out;
} stream230;
// Packed signed little endian. Caller supplies width 2 or 3 accessible bytes.
int16_t unpack230(const uint8_t *, unsigned width);
void pack230(uint8_t *, unsigned width, int16_t sample);
int16_t linear230(int16_t a, int16_t b, uint16_t fraction);
// Setup only. Pitch multiplier and returned step are Q16. Zero on rejection.
uint32_t ratio230(uint32_t source_hz, uint32_t output_hz, uint32_t pitch);
uint32_t pb230(void *, const fw_block *);
#ifdef __cplusplus
}
#endif
#endif
