#include "fm.h"
fm245 fixture;
int16_t window[32];
static const fw_midi notes[] = {
    {144, 50, 100}, {145, 57, 90}, {146, 65, 84}, {147, 76, 80}};
const fw_block block = {{0, 48000, 32}, notes, 4};
void setup(unsigned graph) {
  fixture.tables.wave = p229_wave;
  fixture.tables.pitch = p229_pitch;
  fixture.out = window;
  fixture.graph = graph;
  fixture.depth = 80;
  fixture.feedback = 32;
}
