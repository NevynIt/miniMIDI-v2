// The R13 model in C++, with a history for scrubbing each read boundary.
// The R34 service below runs unchanged on a read-only in-memory FAT16 volume.
#include <cstddef>
#include <cstdint>
#include <cstring>
static void poll();
static void sendBytes(const uint8_t *, unsigned);
#include "../r34/service.hpp"
#include "diskio.h"

namespace {
constexpr int N = 1024;
constexpr int64_t unit = 1000000, chunk = 2048 * unit;
uint32_t timings[N];
struct Frame {
  uint32_t elapsed, incidents;
  float fraction[8];
};
static_assert(sizeof(Frame) == 40);
Frame frames[N];
double stats[7];
} // namespace
extern "C" uint32_t *durations() { return timings; }
extern "C" Frame *history() { return frames; }
extern "C" double *replay(unsigned n, unsigned rate, unsigned kib) {
  if (!(n == 1 || n == 2 || n == 4 || n == 8) || rate < 96000 ||
      rate > 576000 || kib < 4 || kib > 1024)
    return nullptr;
  int64_t max = kib * 1024 * unit, low = max, fill[8] = {};
  for (unsigned j = 0; j < n; ++j)
    fill[j] = max;
  int64_t clock = 0, miss = 0, active = 0;
  unsigned incidents = 0;
  double first = -1, area = 0;
  for (unsigned i = 0; i < N; ++i) {
    if (!timings[i] || timings[i] > 100000)
      return nullptr;
    auto &frame = frames[i];
    unsigned slot = i % n;
    auto need = fill[slot] + chunk - max;
    auto dt = timings[i] + (need > 0 ? (need + rate - 1) / rate : 0);
    for (unsigned j = 0; j < n; ++j) {
      auto before = fill[j], after = before - dt * rate;
      if (after < 0) {
        auto when = clock + double(before) / rate;
        if (first < 0 || when < first)
          first = when;
        incidents += before > 0;
        miss -= after;
        area += before * (double(before) / rate) * 0.5;
        after = 0;
      } else
        area += double(dt) * (before + after) * 0.5;
      if (after < low)
        low = after;
      fill[j] = after;
      frame.fraction[j] = double(after) / max;
    }
    clock += dt;
    active += timings[i];
    frame.elapsed = clock;
    frame.incidents = incidents;
    fill[slot] += chunk;
  }
  stats[0] = double(N * chunk / active);
  stats[1] = double(low / unit);
  stats[2] = area / (clock * n * unit);
  stats[3] = incidents;
  stats[4] = double(miss) / rate;
  stats[5] = first;
  stats[6] = clock;
  return stats;
}

namespace {
// The kit occupies the first MiB. All remaining sectors are zero.
uint8_t volume[1024 * 1024], response[820000];
FATFS fs;
unsigned used, reads, mode, now;
bool offline, overflow;
} // namespace
static void poll() { midi.poll(now); }
static void sendBytes(const uint8_t *p, unsigned n) {
  if (n > sizeof response - used) {
    overflow = true;
    return;
  }
  memcpy(response + used, p, n);
  used += n;
}
extern "C" uint8_t *disk() { return volume; }
extern "C" uint8_t *wire() { return response; }
extern "C" DSTATUS disk_status(BYTE d) { return d || offline ? STA_NOINIT : 0; }
extern "C" DSTATUS disk_initialize(BYTE d) { return disk_status(d); }
extern "C" DRESULT disk_ioctl(BYTE, BYTE, void *) { return RES_PARERR; }
extern "C" DRESULT disk_read(BYTE d, BYTE *buf, LBA_t pos, UINT n) {
  if (mode == 3 && reads == 40)
    offline = true;
  if (disk_status(d) || pos >= 32768 || !n || n > 32768 - pos || reads >= 431)
    return RES_ERROR;
  // Replay one measured USB wait per logical request. No wall-clock sleeps.
  unsigned delay = timings[reads++];
  while (delay > 50) {
    now += 50;
    delay -= 50;
    poll();
  }
  now += delay;
  poll();
  unsigned offset = pos * 512;
  for (unsigned i = 0; i < 512 * n; ++i)
    buf[i] = offset + i < sizeof volume ? volume[offset + i] : 0;
  return RES_OK;
}
extern "C" double *snapshot(unsigned fault) {
  for (auto &note : midi.velocity)
    note = 0;
  midi.due = midi.events = midi.late = midi.worst = 0;
  used = reads = now = 0;
  overflow = false;
  mode = fault;
  offline = fault == 1;
  poll();
  // Flip a byte within START.HTM for exactly one attempt.
  if (mode == 2)
    volume[65000] ^= 1;
  bool pass = f_mount(&fs, "", 1) == FR_OK && serve() && !overflow;
  f_mount(nullptr, "", 0);
  if (mode == 2)
    volume[65000] ^= 1;
  if (!pass) {
    used = 0;
    fallback();
  }
  unsigned during = midi.events;
  for (unsigned i = 0; i < 400; ++i) {
    now += 50;
    poll();
  }
  stats[0] = pass;
  stats[1] = used;
  stats[2] = reads;
  stats[3] = during;
  stats[4] = midi.events - during;
  stats[5] = midi.worst;
  stats[6] = midi.late;
  return stats;
}
