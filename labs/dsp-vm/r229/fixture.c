#include "synth.h"
// Target replay entry, independent of startup, I/O and host assertions.
int fixture229(p229 *p, int16_t window[32]) {
  const fw_midi attacks[] = {
      {144, 0, 1}, {144, 127, 127}, {144, 60, 127}, {144, 64, 127}};
  fw_block b = {{0, 48000, 32}, attacks, 4};
  p229_init(p, (p229_tables){p229_wave, p229_pitch});
  p->output = window;
  for (unsigned block = 0; block < 2; block++) {
    b.clock.first = block * 32;
    if (p229_pb(p, &b) != 32)
      return 0;
  }
  for (unsigned i = 0; i < 6; i++)
    if (!p->state.voices[i].velocity)
      return 0;
  return 1;
}
