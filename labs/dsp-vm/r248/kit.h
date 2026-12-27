#ifndef MM248_H
#define MM248_H
#include "pcm.h"
#include "synth.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { VERSION248 = 1, KICK248 = 0, SNARE248, CLOSED248, OPEN248, HITS248 };
typedef struct {
  uint32_t phase, step, noise;
  int16_t last;
  uint16_t level;
  uint8_t velocity;
} hit248;
typedef struct {
  const uint32_t *wave;
  view230 snare;
  hit248 hit[4];
  int16_t *out;
  uint32_t seed, cuts, misses;
  uint8_t trim[4], choke;
} kit248;
void reset248(kit248 *, uint32_t seed);
uint32_t pb248(void *, const fw_block *);
#ifdef __cplusplus
}
#endif
#endif
