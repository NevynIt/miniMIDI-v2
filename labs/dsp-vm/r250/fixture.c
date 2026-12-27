#include "delay.h"
static _Alignas(64) mm_cell ring[512];
static const int16_t source[32] = {20000, -13000, 4000};
int16_t window[32];
const fw_block block = {{0, 48000, 32}, 0, 0};
delay250 fixture = {.ring = ring,
                    .input = source,
                    .output = window,
                    .cells = 512,
                    .head = 16376,
                    .phase = 0xf0000000,
                    .taps = {98304, 178957, 4, CHORUS250},
                    .previous = {163840, 178957, 5, CHORUS250},
                    .started = 1,
                    .wet = 32768,
                    .feedback = 16384};
