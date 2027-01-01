#pragma once
// Core 0 owns FatFs and publishes mono PCM16 windows. No file calls on core 1.
// Media descriptors use offsets from the HAL base in Frame.reserved, also on
// WASM.
#include "ff.h"
#include "diskio.h"
#include <cstdint>
#include <cstring>

namespace media {
using B = uint8_t;
using U = uint32_t;
struct Clip {
  U frames, rate, capacity, root;
  volatile U produced, consumed, request, ready;
  short *pcm() { return reinterpret_cast<short *>(this + 1); }
};
static_assert(sizeof(Clip) == 32);
inline U little(const B *p) {
  return p[0] | U(p[1]) << 8 | U(p[2]) << 16 | U(p[3]) << 24;
}
inline U pair(const B *p) { return p[0] | U(p[1]) << 8; }
inline bool take(FIL &f, void *dst, U n) {
  UINT got = 0;
  return f_read(&f, dst, n, &got) == FR_OK && n == got;
}
struct Track {
  FIL file;
  Clip *clip;
  U start, step, channels;
  bool bad;
  bool open(const char *name, Clip *out, U room, U root, bool streaming) {
    clip = out;
    *out = {};
    if (f_open(&file, name, FA_READ) != FR_OK)
      return false;
    B h[40];
    if (!take(file, h, 12) || memcmp(h, "RIFF", 4) ||
        memcmp(h + 8, "WAVE", 4) || little(h + 4) > f_size(&file) - 8)
      return false;
    U end = little(h + 4) + 8;
    U rate = 0, bytes = 0;
    for (U pos = 12; pos <= end && end - pos >= 8;) {
      if (f_lseek(&file, pos) != FR_OK || !take(file, h, 8))
        return false;
      auto size = little(h + 4);
      pos += 8;
      if (size > end - pos)
        return false;
      if (!memcmp(h, "fmt ", 4)) {
        if (size < 16 || !take(file, h, size < 40 ? size : 40))
          return false;
        auto kind = pair(h), bits = pair(h + 14);
        channels = pair(h + 2);
        rate = little(h + 4);
        step = pair(h + 12);
        const B pcm[] = {1,   0, 0, 0,   0, 0,  16,  0,
                         128, 0, 0, 170, 0, 56, 155, 113};
        if ((kind != 1 &&
             !(kind == 65534 && size >= 40 && pair(h + 18) == bits &&
               !memcmp(h + 24, pcm, 16))) ||
            (channels != 1 && channels != 2) || (bits != 16 && bits != 24) ||
            rate < 8000 || rate > 96000 || step != channels * (bits / 8))
          return false;
      } else if (!memcmp(h, "data", 4)) {
        start = pos;
        bytes = size;
      }
      if (bytes && rate)
        break;
      if (size == end - pos)
        break;
      pos += size + (size & 1);
    }
    if (!bytes || !step || bytes % step || !rate || room <= sizeof(Clip))
      return false;
    U capacity = (room - sizeof(Clip)) / 2;
    if (bytes / step > capacity && !streaming)
      return false;
    if (f_lseek(&file, start) != FR_OK)
      return false;
    out->rate = rate;
    out->frames = bytes / step;
    out->root = root;
    out->capacity = capacity;
    bad = false;
    while (out->produced < capacity && out->produced < out->frames)
      if (!refill())
        return false;
    return true;
  }
  bool refill() {
    if (!clip || bad)
      return false;
    auto &c = *clip;
    U request = c.request;
    if (request != c.ready) {
      if (f_lseek(&file, start) != FR_OK)
        return false;
      c.produced = 0;
      c.ready = request;
    }
    U pos = c.produced, r = c.consumed;
    if (pos >= c.frames || r > pos || pos - r >= c.capacity)
      return true;
    U at = pos % c.capacity;
    U n = c.capacity - (pos - r);
    // Batch steady-state refills. With a shared sector cache, alternating
    // short reads across several layers would reread the same sectors.
    if (pos >= c.capacity && n < 256)
      return true;
    if (n > c.capacity - at)
      n = c.capacity - at;
    if (n > c.frames - pos)
      n = c.frames - pos;
    if (n > 256)
      n = 256;
    B raw[1536];
    if (!take(file, raw, n * step))
      return false;
    auto *dst = c.pcm() + at;
    for (U i = 0; i < n; ++i) {
      const B *p = raw + (i + 1) * step - 2;
      int x = int16_t(pair(p));
      if (channels == 2)
        x = (x + int16_t(pair(p - step / 2))) / 2;
      dst[i] = short(x);
    }
    __atomic_signal_fence(__ATOMIC_RELEASE);
    c.produced = pos + n;
    return true;
  }
};
inline Track tracks[4];
inline FATFS fs;
inline U used;
inline B *base;
inline unsigned errors;
inline void clear() {
  for (U i = 0; i < used; i++)
    f_close(&tracks[i].file);
  if (base)
    f_mount(nullptr, "", 0);
  base = nullptr;
  used = errors = 0;
}
inline void service() {
  for (U i = 0; i < used; i++) {
    auto &t = tracks[i];
    if (t.bad || !t.clip || t.clip->frames <= t.clip->capacity)
      continue;
    if (!t.refill()) {
      t.bad = true;
      errors |= 1u << i;
    }
  }
}
// Second MM2 mount. Per-layer budget in KiB includes descriptor and PCM.
inline bool load(const B *p, U bytes, B *space, U budget, bool mounted) {
  clear();
  if (!bytes)
    return true;
  if (bytes < 5 || memcmp(p, "MMS1", 4) || !p[4] || p[4] > 4 || budget < 16)
    return false;
  base = space;
  const U count = p[4];
  U next = 16;
  memset(base, 0, 16);
  mounted = mounted && f_mount(&fs, "", 1) == FR_OK;
  p += 5;
  bytes -= 5;
  for (U i = 0; i < count; i++) {
    if (bytes < 5)
      return false;
    const U room = p[0] * 1024, root = p[1], stream = p[2], len = p[3];
    if (room < 4096 || room > budget - next || root > 127 || stream > 1 ||
        !len || bytes < 4 + len || memchr(p + 4, 0, len))
      return false;
    char name[256];
    memcpy(name, p + 4, len);
    name[len] = 0;
    if (strchr(name, ':') || strstr(name, ".."))
      return false;
    p += len + 4;
    bytes -= len + 4;
    Track &track = tracks[used++];
    track = {};
    if (mounted && track.open(name, reinterpret_cast<Clip *>(space + next),
                              room, root, stream)) {
      reinterpret_cast<U *>(space)[i] = next;
    } else {
      errors |= 1u << i;
      track.bad = true;
    }
    next += room;
  }
  return !bytes;
}
} // namespace media
