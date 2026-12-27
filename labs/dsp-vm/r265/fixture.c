#include "room.h"
static _Alignas(64) mm_cell cells[CELLS265];
room265 fixture;
int16_t window[32];
static const int16_t impulse[32] = {16384};
const fw_block block = {{0, 48000, 32}, 0, 0};
unsigned replay(void) {
  mm_arena a;
  fixture.out = window;
  fixture.decay = 24576;
  if (!mm_init(&a, cells, CELLS265) || !prepare265(&fixture, &a))
    return 0;
  // Start just before wrap to exercise the complete return in one block.
  fixture.pre.head = 511;
  fixture.pre.ring[8].pcm[15] = impulse[0];
  fixture.cursor[0] = 1300;
  fixture.lines[40].pcm[20] = 16384;
  return pb265(&fixture, &block);
}
