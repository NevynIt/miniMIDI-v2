#include "mixed.h"
uint32_t scale267(mix267 *m, uint32_t level) {
  unsigned peak = 0;
  for (unsigned i = 0; i < 32; i++) {
    int y = m->input.pcm[i] * (int)level / 32768;
    m->output.pcm[i] = y;
    unsigned mag = y < 0 ? -y : y;
    if (mag > peak)
      peak = mag;
  }
  return peak;
}
