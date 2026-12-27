#ifndef MM225_H
#define MM225_H
#include "memory.h"
#include "mm_comm.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { VERSION225 = 1, HELD225 = 16, FANS225 = 3 };
typedef struct {
  uint16_t scale; // absolute pitch classes, zero = chromatic
  int8_t transpose, interval[2];
  uint8_t split, extra, cc_in, cc_out, invert;
} rule225;
typedef struct {
  uint8_t input, cable, channel, key, dest, n, pitch[3];
} held225;
typedef struct {
  held225 notes[HELD225];
  uint8_t used, pedal, value;
} state225;
typedef enum { OK225, INVALID225, FULL225, NOTES225 } result225;
typedef struct {
  const mc_window *in[2];
  rule225 rule;
  state225 state[2];
  mc_window out[2];
  mm_cell *control; // optional exclusive persistent R207 cell
  uint8_t result; // result225
  uint8_t current, mapped, detach; // bit per input, release before consuming
} transform225;
// Success returns 32. Publish output prefixes only on success.
uint32_t pb225(void *, const fw_block *);
#ifdef __cplusplus
}
#endif
#endif
