// Memory-backed file callbacks for the original lab examples only.
// The file pool and waveform buffers are browser-side test infrastructure.
#include "rehearsal.hpp"
#include <emscripten/emscripten.h>
using namespace r134;
#define API extern "C" EMSCRIPTEN_KEEPALIVE
static Slot slot;
static Reader reader;
struct Entry {
  char name[64];
  unsigned offset, size;
};
static Entry entries[12];
static unsigned used, count, calls, transferred;
static char path[64];
static uint8_t pool[860000], marks[4000];
static int16_t pcm[2][4000 * 48];
static unsigned metrics[16];
static Entry *find(const char *p) {
  for (unsigned i = 0; i < count; ++i)
    if (!strcmp(p, entries[i].name))
      return &entries[i];
  return nullptr;
}
static IO io{
    nullptr,
    [](void *, const char *name, Stamp &s) {
      auto f = find(name);
      if (!f)
        return false;
      s = {f->size, 134};
      return true;
    },
    [](void *, const char *name, uint32_t pos, uint8_t *dst, unsigned n) {
      auto f = find(name);
      if (!f || n > Chunk || pos > f->size || n > f->size - pos)
        return false;
      memcpy(dst, pool + f->offset + pos, n);
      transferred += n;
      ++calls;
      return true;
    },
    nullptr};
API char *filename() { return path; }
API uint8_t *addfile(unsigned size) {
  if (count == 12 || size > sizeof(pool) - used ||
      !memchr(path, 0, sizeof path) || !validPath(path) || find(path))
    return nullptr;
  auto &f = entries[count++];
  strcpy(f.name, path);
  f.offset = used;
  f.size = size;
  used += size;
  return pool + f.offset;
}
API int16_t *left() { return pcm[0]; }
API int16_t *right() { return pcm[1]; }
API uint8_t *timeline() { return marks; }
API unsigned *run(unsigned ordinal, unsigned key, unsigned delay) {
  if (key > 127 || delay > 130 || !memchr(path, 0, sizeof path))
    return nullptr;
  calls = transferred = 0;
  if (slot.prepare(reader, io, path, ordinal, 1) != Error::ok)
    return nullptr;
  auto &s = slot.s;
  auto &p = slot.player;
  metrics[0] = s.zones;
  metrics[1] = s.info.bank;
  metrics[2] = s.info.program;
  metrics[3] = transferred - reader.transferred;
  metrics[4] = calls * delay;
  metrics[5] = 0;
  for (unsigned i = 0; i < s.zones; i++)
    metrics[5] += slot.resident(i);
  Rehearsal demo(slot, delay, key);
  for (unsigned ms = 0; ms < 4000; ++ms) {
    auto reads = demo.reads, missing = p.stats.missing;
    demo.tick(io, ms, pcm[0] + ms * 48, pcm[1] + ms * 48);
    marks[ms] =
        (reads != demo.reads ? 1 : 0) | (missing != p.stats.missing ? 2 : 0);
  }
  metrics[6] = demo.reads;
  metrics[7] = demo.bytes;
  metrics[8] = p.stats.starved;
  metrics[9] = p.stats.missing;
  metrics[10] = p.stats.attacks;
  metrics[11] = p.stats.peakVoices;
  metrics[12] = reader.transferred;
  metrics[13] = s.bytes;
  return demo.retries ? nullptr : metrics;
}
