#include "cv.h"
const fw_block block = {{0, 48000, 32}, 0, 0};
static const mc_window events = {{0, 48000, 32},
                                 4,
                                 {{0, {0x90, 72, 100}},
                                  {0, {248, 0, 0}},
                                  {0, {0x90, 127, 99}},
                                  {0, {128, 127, 0}}}};
static const uint8_t offsets[] = {1, 7, 9, 31};
cv233 fixture = {.zero = 60, .in = &events, .offset = offsets};
unsigned replay(void) { return pb233(&fixture, &block); }
