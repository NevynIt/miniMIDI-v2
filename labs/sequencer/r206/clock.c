#include "clock.h"

int frame_start(frame_source *source, uint64_t epoch, uint64_t first, uint32_t rate) {
  if (!source || !rate || first % FW_FRAMES || first > UINT64_MAX - FW_FRAMES)
    return 0;
  source->next.epoch = epoch;
  source->next.block.first = first;
  source->next.block.rate = rate;
  source->next.block.frames = FW_FRAMES;
  return 1;
}

int frame_next(frame_source *source, frame_tick *out) {
  if (!source || !out || out == &source->next ||
      source->next.block.frames != FW_FRAMES || !source->next.block.rate ||
      source->next.block.first > UINT64_MAX - FW_FRAMES)
    return 0;
  out->epoch = source->next.epoch;
  out->block.first = source->next.block.first;
  out->block.rate = source->next.block.rate;
  out->block.frames = FW_FRAMES;
  source->next.block.first += FW_FRAMES;
  return 1;
}
