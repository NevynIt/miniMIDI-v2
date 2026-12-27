#include "clock.h"
/* Browser adapter only. Host calls accept and return exact wasm i64s. */
static frame_source source;
static frame_tick last;
int start(uint64_t epoch, uint64_t first, uint32_t rate) {
  return frame_start(&source, epoch, first, rate);
}
int step(void) { return frame_next(&source, &last); }
uint64_t epoch(void) { return last.epoch; }
uint64_t first(void) { return last.block.first; }
uint32_t frames(void) { return last.block.frames; }
uint32_t rate(void) { return last.block.rate; }
