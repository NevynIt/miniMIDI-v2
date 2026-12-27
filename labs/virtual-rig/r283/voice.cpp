#include "voice.hpp"
static Voice213 local[3];
extern "C" int reference(unsigned i, unsigned frame, unsigned event,
                         int16_t *out, bool reset) {
  if (reset)
    init213(&local[i]);
  fw_midi m = {(uint8_t)event, 60, 90};
  fw_block b = {{frame, 48000, 32}, &m, !!event};
  if (pulse213(&local[i], &b) != 32)
    return 0;
  for (unsigned j = 0; j < 32; j++)
    out[j] = local[i].pcm[j];
  return 1;
}
