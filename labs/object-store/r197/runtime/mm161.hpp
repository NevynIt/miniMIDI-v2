#pragma once
#include "project.hpp"

// One monophonic streamed voice. Call service in the storage phase, then
// split render at event boundaries (48 kHz). Never perform I/O in render.
namespace mm161 {
class Stream {
  struct Page {
    uint32_t index;
    uint8_t data[Chunk];
  };
  Page pages[3]{};
  const Project *owner = nullptr;
  Source media{};
  uint32_t token = 0, start = 0, size = 0, rate = 0, frameCount = 0, step = 0;
  unsigned root = 0, stride = 0, key = 0, velocity = 0, release = 0;
  uint64_t cursor = 0;
  static constexpr unsigned slot(unsigned i) { return i ? 1 + (i & 1) : 0; }
  Status stop(Status error) {
    panic();
    owner = nullptr;
    media = {};
    return state = error;
  }
  bool fill(Page &page, unsigned i, const Source &s, uint32_t offset,
            uint32_t bytes) {
    uint32_t pos = i * Chunk;
    if (pos >= bytes)
      return false;
    unsigned amount = bytes - pos > Chunk ? Chunk : bytes - pos;
    if (!s.read(offset + pos, page.data, amount))
      return false;
    page.index = i;
    readBytes += amount;
    reads++;
    return true;
  }
  bool sample(uint32_t pos, int &l, int &r) const {
    uint32_t off = pos * stride, index = off / Chunk;
    const Page &p = pages[slot(index)];
    if (p.index != index)
      return false;
    auto d = p.data + off % Chunk;
    l = int16_t(d[0] | (d[1] << 8));
    r = stride == 2 ? l : int16_t(d[2] | (d[3] << 8));
    return true;
  }

public:
  Stream() {} // Keep static page storage in BSS.
  Status state = Status::missing;
  unsigned reads = 0, readBytes = 0, underruns = 0;
  bool active() const { return velocity != 0; }
  uint32_t frames() const { return frameCount; }
  uint32_t sampleRate() const { return rate; }
  bool ready() const { return owner != nullptr; }
  void panic() {
    velocity = release = 0;
    cursor = 0;
  }
  void detach() { stop(Status::lost); }
  Status load(const Project &project, const char *name, unsigned rootKey = 60,
              uint32_t budget = UINT32_MAX) {
    if (budget < sizeof(Stream))
      return Status::memory;
    if (active())
      return Status::busy;
    if (!project.live())
      return Status::lost;
    auto e = project.find(name);
    if (!e)
      return Status::missing;
    uint8_t header[512];
    unsigned n = e->size < sizeof header ? e->size : sizeof header;
    if (n < 44 || rootKey > 127)
      return Status::format;
    if (!project.read(name, 0, header, n))
      return Status::io;
    const auto p = header;
    const unsigned channels = p[22], hz = le(p + 24), block = 2 * channels;
    if (memcmp(p, "RIFF", 4) || le(p + 4) != e->size - 8 ||
        memcmp(p + 8, "WAVEfmt ", 8) || le(p + 16) != 16 || p[20] != 1 ||
        p[21] || p[23] || channels < 1 || channels > 2 || hz < 4000 ||
        hz > 96000 || le(p + 28) != hz * block ||
        le(p + 32) != (block | (16u << 16)))
      return Status::format;
    unsigned pos = 36;
    if (n >= 512 && !memcmp(p + pos, "JUNK", 4) && le(p + 40) == 460)
      pos = 504;
    if (memcmp(p + pos, "data", 4))
      return Status::format;
    unsigned bytes = le(p + pos + 4);
    if (!bytes || bytes != e->size - pos - 8 || bytes % block)
      return Status::format;
    // Stage in scratch so even a short read leaves the current patch intact.
    // While idle a rolling page is disposable. Keep the pinned attack.
    auto &temp = pages[1];
    temp.index = UINT32_MAX;
    uint32_t offset = e->offset + pos + 8;
    auto src = project.source();
    if (!fill(temp, 0, src, offset, bytes))
      return src.live() ? Status::io : Status::lost;
    owner = &project;
    token = project.token();
    media = src;
    start = offset;
    size = bytes;
    stride = block;
    frameCount = size / stride;
    rate = hz;
    root = rootKey;
    pages[0].index = 0;
    memcpy(pages[0].data, temp.data, size < Chunk ? size : Chunk);
    pages[1].index = pages[2].index = UINT32_MAX;
    reads = 1;
    readBytes = size < Chunk ? size : Chunk;
    underruns = 0;
    panic();
    return state = Status::ok;
  }
  Status note(unsigned k, unsigned v, uint32_t bytesPerSecond = UINT32_MAX) {
    if (k > 127 || v > 127)
      return Status::format;
    if (!v) {
      off(k);
      return state;
    }
    if (!owner)
      return state;
    if (owner->token() != token || !media.live())
      return stop(Status::lost);
    if (active())
      return Status::busy;
    // Q20 semitone multipliers. Keep the intermediate in 64 bits.
    static constexpr uint32_t semis[] = {1048576, 1110928, 1176987, 1246974,
                                         1321123, 1399681, 1482910, 1571089,
                                         1664511, 1763488, 1868350, 1979448};
    int d = int(k) - int(root), oct = (d + 132) / 12 - 11;
    uint64_t speed = uint64_t(rate) * semis[(d + 132) % 12];
    if (oct >= 0)
      speed <<= oct;
    else
      speed >>= -oct;
    if (((speed * stride + 1048575) >> 20) > bytesPerSecond)
      return Status::bandwidth;
    uint32_t increment = uint32_t((speed + 384000) / 768000);
    // One service per 48 frames must be enough to cross at most one page.
    if (!increment ||
        uint64_t(increment) * 48 * stride > (Chunk - stride) * 65536u)
      return Status::bandwidth;
    step = increment;
    cursor = 0;
    key = k;
    velocity = v;
    release = 0;
    return Status::ok;
  }
  void off(unsigned k) {
    if (active() && key == k && !release)
      release = 64;
  }
  Status service() {
    if (!owner)
      return state;
    if (owner->token() != token || !media.live())
      return stop(Status::lost);
    if (!active())
      return state;
    uint32_t current = uint32_t(cursor >> 16) * stride / Chunk;
    for (unsigned i = current; i <= current + 1 && i <= (size - 1) / Chunk;
         ++i) {
      auto &p = pages[slot(i)];
      if (p.index == i)
        continue;
      if (!fill(p, i, media, start, size))
        return stop(media.live() ? Status::io : Status::lost);
      break;
    }
    return state;
  }
  void render(int16_t *out, unsigned frames) {
    for (unsigned i = 0; i < frames; ++i) {
      out[0] = out[1] = 0;
      if (active()) {
        unsigned a = unsigned(cursor >> 16), b = a + 1 < frameCount ? a + 1 : a;
        int l, r, x, y;
        if (!sample(a, l, r) || !sample(b, x, y)) {
          ++underruns;
          stop(Status::underrun);
        } else {
          auto scale = [&](int u, int v) {
            int t = u + int(int64_t(v - u) * (cursor & 65535) / 65536);
            return int16_t(t * int(velocity) * int(release ? release : 64) /
                           (127 * 64));
          };
          out[0] = scale(l, x);
          out[1] = scale(r, y);
          cursor += step;
          if ((cursor >> 16) >= frameCount || (release && !--release))
            panic();
        }
      }
      out += 2;
    }
  }
};
} // namespace mm161
