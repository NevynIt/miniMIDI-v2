#pragma once
#include "prepare.hpp"
namespace r142 {
inline bool aligned(unsigned begin, unsigned end, Target t) {
  if (!end)
    return true;
  if (t.half || t.octaves > 3 || t.down > 2 || begin >= end)
    return false;
  unsigned div = 1u << (t.octaves + t.down);
  return !(begin % div || end % div);
}
// Exact loop mapping. Re-filter the sustain as a periodic signal with
// history on both sides. Input may seek only at loop/segment boundaries.
template <class Read, class Write, class Service>
bool window(Prepare &work, Form src, Target t, unsigned begin, unsigned end,
            Read read, Write write, Service service) {
  auto out = layout(src, t);
  if (!out.bytes || end > src.frames || !aligned(begin, end, t))
    return false;
  const unsigned factor = 1u << (t.octaves + t.down);
  if (!end || factor == 1)
    return work.convert(src, t, read, write, service);
  const unsigned width = src.channels * (src.bits / 8);
  const unsigned pad = 32 * factor;
  if (src.frames > UINT32_MAX / width - 2 * pad || !service())
    return false;
  header(work.output, out);
  if (!write(work.output, 512))
    return false;
  unsigned clips = 0;
  auto segment = [&](unsigned first, unsigned limit, bool periodic) {
    if (first == limit)
      return true;
    const unsigned left = periodic ? pad : std::min(first, pad);
    const unsigned right = periodic ? pad : std::min<unsigned>(src.frames - limit, pad);
    Form part{0, left + limit - first + right, src.rate, src.bits,
              src.channels};
    unsigned ignore = 512 + (left / factor) * out.channels * 2;
    unsigned take = ((limit - first + factor - 1) / factor) * out.channels * 2;
    const unsigned span = (limit - first) * width;
    auto pull = [&](unsigned pos, uint8_t *d, unsigned n) {
      if (!periodic)
        return read(src.offset + (first - left) * width + pos, d, n);
      unsigned at = (span - (left * width) % span) % span;
      unsigned off = pos % span;
      at = off >= span - at ? off - (span - at) : at + off;
      while (n) {
        unsigned amount = std::min(n, span - at);
        if (!service() || !read(src.offset + first * width + at, d, amount))
          return false;
        d += amount;
        n -= amount;
        at = 0;
      }
      return true;
    };
    auto slice = [&](const uint8_t *p, unsigned n) {
      unsigned skip = std::min(ignore, n);
      ignore -= skip;
      unsigned k = std::min(take, n - skip);
      take -= k;
      return !k || write(p + skip, k);
    };
    if (!work.convert(part, t, pull, slice, service) || take)
      return false;
    clips += work.clipped;
    return true;
  };
  if (!segment(0, begin, false) || !segment(begin, end, true) ||
      !segment(end, src.frames, false))
    return false;
  work.clipped = clips;
  return true;
}
} // namespace r142
