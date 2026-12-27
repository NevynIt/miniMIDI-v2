#ifndef MM_P03_MIX_H
#define MM_P03_MIX_H
#include "memory.h"
#if FW_VERSION != 1 || MM_MEMORY_VERSION != 1 || FW_FRAMES != 32
#error incompatible FW-P03 providers
#endif
#ifdef __cplusplus
extern "C" {
#endif
enum { P03_VERSION = 1, P03_IN = 16, P03_OUT = 4, P03_ONE = 32768 };
typedef struct {
  const int16_t *input[P03_IN];
  int16_t *output[P03_OUT];
  unsigned inputs, outputs;
  // Signed Q15 including both endpoints. Zero-init, or prime current before
  // dispatch.
  int32_t current[P03_OUT][P03_IN], target[P03_OUT][P03_IN];
  uint16_t muted; // bit per input, after automation
  uint16_t pre[P03_IN], peak[P03_OUT], clips[P03_OUT];
} p03_mix;
enum { P03_OK = 0, P03_LAYOUT, P03_GAIN, P03_CLOCK };
// Linear balance for an explicit pair of mono outputs. 64 is center.
int p03_pan(int32_t level, unsigned pan, int32_t pair[2]);
int32_t p03_ramp(int32_t from, int32_t to, unsigned sample); // 0..31
uint16_t p03_peak(int16_t sample);
uint32_t p03_process(p03_mix *);
uint32_t p03_pb(void *, const fw_block *);
#ifdef __cplusplus
}
#endif
#endif
