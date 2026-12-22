#pragma once
#include "adapter.hpp"
#include <new>

// The selection is the only persistent metadata. No retained library catalogue,
// borrowed file pointers, filesystem allocations, or reads in render().
namespace r134::detail {
using Region = samples::Region;
inline unsigned u16(const uint8_t *p) { return p[0] | (p[1] << 8); }
inline uint32_t u32(const uint8_t *p) { return u16(p) | (u16(p + 2) << 16); }
inline int roundJS(double v) { return int(std::floor(v + .5)); }
inline double db(double level) { return std::pow(10., level / 20.); }
inline bool white(char c) { return c == 32 || c == 9 || c == 10 || c == 13; }
inline void title(Info &i, const char *s, unsigned n) {
  while (n && white(*s))
    ++s, --n;
  if (n >= sizeof(i.title)) {
    n = sizeof(i.title) - 1;
    while (n && (uint8_t(s[n]) & 192) == 128)
      --n;
  }
  unsigned j = 0;
  for (; j < n && s[j]; ++j)
    i.title[j] = uint8_t(s[j]) < 32 ? ' ' : s[j];
  while (j && white(i.title[j - 1]))
    --j;
  i.title[j] = 0;
}
struct Range {
  uint32_t at, size;
};
enum Part {
  smpl,
  phdr,
  pbag,
  pgen,
  inst,
  ibag,
  igen,
  shdr,
  pmod,
  imod,
  fmt,
  data,
  parts
};
struct Wave {
  uint32_t offset, frames, rate, begin, end;
  uint8_t channels, bits;
};
struct Page {
  unsigned file, base, stamp;
  uint8_t data[Chunk];
};

struct Job {
  Reader &reader;
  IO io;
  const char *path;
  uint32_t generation;
  Selection *s;
  Error error = Error::ok;
  Stamp source{};
  unsigned count = 0, chars = 0, tick = 0, steps = 0;
  // The XML scratch and decoded WAV headers are dead during an SF2 load.
  // Reuse that space so bag, generator and sample records can stay hot.
  struct Loose {
    Page pages[Pages];
    Wave wave[Files];
    char ref[Path], value[Path];
    alignas(8) uint8_t xml[2048];
  };
  struct Bank {
    Page pages[Pages + 2];
  };
  union {
    Loose loose;
    Bank bank;
  };
  Page *pages;
  unsigned pageCount;
  Range part[parts];
  samples::File files[Files];
  Region regions[Regions];
  Job(Reader &r, IO i, const char *p, uint32_t id, Selection *slot)
      : reader(r), io(i), path(p), generation(id), s(slot) {
    reader.reads = reader.transferred = 0;
  }
  bool fail(Error e = Error::malformed) {
    if (error == Error::ok)
      error = e;
    return false;
  }
  bool alive() { return io.current(generation) || fail(Error::cancelled); }
  bool step() {
    if (++steps > 131072)
      return fail(Error::limit);
    return (steps % 64) || alive();
  }
  const char *name(unsigned i) {
    return i == 0 ? path : reinterpret_cast<char *>(s->image + files[i].name);
  }
  bool add(const char *p, unsigned &i) {
    for (i = 0; i < count; ++i)
      if (!strcmp(p, name(i)))
        return true;
    unsigned n = strlen(p) + 1;
    if (count == Files || chars + n > Image)
      return fail(Error::limit);
    Stamp &f = s->files[count];
    if (!count)
      f = source;
    else if (!alive() || !io.stat(io.ctx, p, f))
      return fail(Error::missing);
    if (!f.size)
      return fail();
    memcpy(s->image + chars, p, n);
    files[count++] = {f.size, 0, chars};
    chars += n;
    return true;
  }
  // Aligned metadata cache. Every successful fill can also service the host.
  bool get(unsigned file, uint32_t pos, void *target, unsigned n) {
    unsigned length = file ? files[file].size : source.size;
    if (pos > length || n > length - pos)
      return fail();
    auto dst = static_cast<uint8_t *>(target);
    while (n) {
      unsigned base = pos / Chunk * Chunk;
      Page *p = pages;
      for (unsigned i = 0; i < pageCount; ++i) {
        auto &q = pages[i];
        if (q.stamp && q.base == base && q.file == file) {
          p = &q;
          break;
        }
        if (q.stamp < p->stamp)
          p = &q;
      }
      if (!p->stamp || p->file != file || p->base != base) {
        if (reader.reads >= 8192)
          return fail(Error::limit);
        auto size = std::min(Chunk, length - base);
        if (!alive() || !io.read(io.ctx, name(file), base, p->data, size))
          return fail(Error::io);
        reader.reads++;
        reader.transferred += size;
        if (!alive())
          return false;
        p->base = base;
        p->file = file;
      }
      p->stamp = ++tick;
      auto size = std::min<unsigned>(n, Chunk - (pos - base));
      memcpy(dst, p->data + (pos - base), size);
      n -= size;
      pos += size;
      dst += size;
    }
    return true;
  }
  bool chunks(unsigned file, uint32_t pos, uint32_t end, unsigned &left,
              unsigned group) {
    while (pos < end) {
      if (!left--)
        return fail(Error::limit);
      uint8_t h[8];
      if (end - pos < 8 || !get(file, pos, h, 8))
        return fail();
      uint32_t n = u32(h + 4);
      pos += 8;
      if (n > end - pos || ((n & 1) && n == end - pos))
        return fail();
      if (!group && !memcmp(h, "LIST", 4)) {
        if (n < 4 || !get(file, pos, h, 4))
          return fail();
        unsigned tag = !memcmp(h, "sdta", 4)   ? 1
                       : !memcmp(h, "pdta", 4) ? 2
                                               : 0;
        if (tag && !chunks(file, pos + 4, pos + n, left, tag))
          return false;
      } else {
        static constexpr const char *tags[] = {"smpl", "phdr", "pbag", "pgen",
                                               "inst", "ibag", "igen", "shdr",
                                               "pmod", "imod", "fmt ", "data"};
        if (group == 1 && !memcmp(h, "sm24", 4))
          return fail(Error::unsupported);
        for (unsigned j = 0; j < parts; ++j) {
          if (memcmp(h, tags[j], 4))
            continue;
          if (!(group == 1 && !j) && !(group == 2 && j && j < fmt) &&
              !(group == 3 && (!j || j >= fmt)))
            continue;
          if (part[j].at)
            return fail();
          part[j] = {pos, n};
        }
      }
      pos += n + (n & 1);
    }
    return true;
  }
  bool riff(unsigned file, bool sf) {
    uint8_t h[12];
    memset(part, 0, sizeof part);
    if (!get(file, 0, h, 12))
      return false;
    uint32_t n = u32(h + 4);
    unsigned size = file ? files[file].size : source.size;
    if (memcmp(h, "RIFF", 4) || memcmp(h + 8, sf ? "sfbk" : "WAVE", 4) ||
        n < 4 || n > size - 8)
      return fail();
    unsigned left = 5000;
    return chunks(file, 12, n + 8, left, sf ? 0 : 3);
  }
  bool window(Region &z) {
    if (z.lo > z.hi || z.low > z.high)
      return false;
    if (z.lo < reader.lo || z.hi > reader.hi)
      s->warnings |= reduced;
    z.lo = std::max(z.lo, reader.lo);
    z.hi = std::min(z.hi, reader.hi);
    return z.lo <= z.hi;
  }
  bool push(Region &z, int pitch, double gain, double pan, double a, double d,
            double sus, double rel) {
    if (s->zones == Regions)
      return fail(Error::limit);
    if (pitch < -32768 || pitch > 32767 || !z.rate || z.rate > 192000)
      return fail();
    auto scale = [&](double n, double lo, double hi, double unit) {
      if (n < lo || n > hi)
        s->warnings |= clipped;
      return roundJS(std::clamp(n, lo, hi) * unit);
    };
    z.cents = pitch;
    z.gain = scale(gain, 0, 15.999, 4096);
    z.pan = scale(pan, -1, 1, 127);
    z.attack = scale(a, 0, 65.535, 1000);
    z.decay = scale(d, 0, 65.535, 1000);
    z.sustain = scale(sus, 0, 1, 32767);
    z.release = scale(rel, 0, 65.535, 1000);
    regions[s->zones++] = z;
    return true;
  }
  bool soundfont(unsigned first, Info *items, unsigned capacity,
                 unsigned &written);
  bool decent();
  Error pack() {
    if (!s->zones)
      return Error::empty;
    using namespace samples;
    unsigned names = 32 + 12 * (count + 1) + 48 * s->zones;
    unsigned n = strlen(s->info.title) + 1;
    unsigned len = names + chars + n;
    if (len > Image)
      return Error::limit;
    auto b = s->image;
    memmove(b + names, b, chars);
    memcpy(b + names + chars, s->info.title, n);
    for (unsigned i = 0; i < count; ++i)
      files[i].name += names;
    Header h{0x31494d4d, len,   0, uint16_t(count), 1, uint16_t(s->zones),
             48,         names, {}};
    Preset p{s->info.bank, s->info.program, 0, uint16_t(s->zones),
             names + chars};
    memcpy(b + 32, files, count * 12);
    memcpy(b + 32 + count * 12, &p, 12);
    memcpy(b + 44 + count * 12, regions, s->zones * 48);
    memcpy(b, &h, 32);
    h.crc = ~update(~0u, b + 12, len - 12);
    memcpy(b, &h, 32);
    Index check;
    if (!check.open(b, len))
      return Error::malformed;
    s->bytes = len;
    return s->verify(io);
  }
  Error run(unsigned first, Info *out, unsigned capacity, unsigned &written) {
    if (!validPath(path))
      return Error::path;
    if (!io.current(generation))
      return Error::cancelled;
    if (suffix(path, ".sf2")) {
      pages = (new (&bank) Bank)->pages;
      pageCount = Pages + 2;
    } else {
      pages = (new (&loose) Loose)->pages;
      pageCount = Pages;
    }
    for (unsigned i = 0; i < pageCount; ++i)
      pages[i].stamp = 0;
    if (!io.stat(io.ctx, path, source))
      return Error::missing;
    if (s) {
      if (reader.lo > reader.hi || reader.hi > 127)
        return Error::malformed;
      memmove(s->path, path, strlen(path) + 1);
      path = s->path;
      s->source = source;
      s->ordinal = first;
      s->generation = generation;
      unsigned file;
      if (!add(path, file))
        return error;
    }
    if (suffix(path, ".sf2")) {
      if (!soundfont(first, out, capacity, written))
        return error;
    } else if (suffix(path, ".dspreset")) {
      if (first)
        return Error::ordinal;
      const char *base = strrchr(path, '/');
      base = base ? base + 1 : path;
      out[0] = {};
      out->count = written = 1;
      title(*out, base, strlen(base) - 9);
      if (s && !decent())
        return error;
    } else
      return Error::unsupported;
    if (s)
      return pack();
    Stamp now;
    if (!io.stat(io.ctx, path, now) || !(source == now))
      return Error::changed;
    return io.current(generation) ? Error::ok : Error::cancelled;
  }
};
static_assert(sizeof(Job) <= sizeof(Reader::scratch));
} // namespace r134::detail

#include "decent.hpp"
#include "soundfont.hpp"

namespace r134 {
inline Error Reader::page(IO io, const char *path, unsigned first, uint32_t id,
                          Info *items, unsigned capacity, unsigned &written) {
  written = 0;
  if (!items || !capacity)
    return Error::limit;
  auto job = new (scratch) detail::Job(*this, io, path, id, nullptr);
  auto e = job->run(first, items, capacity, written);
  if (e != Error::ok)
    written = 0;
  return e;
}
inline Error Reader::describe(IO io, const char *path, unsigned ordinal,
                              uint32_t id, Info &info) {
  unsigned n;
  return page(io, path, ordinal, id, &info, 1, n);
}
inline Error Reader::load(IO io, const char *path, unsigned ordinal,
                          uint32_t id, Selection &s) {
  s.bytes = s.zones = s.warnings = 0;
  s.sealed = false;
  auto job = new (scratch) detail::Job(*this, io, path, id, &s);
  unsigned n;
  auto e = job->run(ordinal, &s.info, 1, n);
  if (e != Error::ok)
    s.bytes = 0;
  return e;
}
// Full MMI1 integrity is deliberately opt-in. Never hash a large bank in
// the interactive path. The first pass seals, subsequent passes compare.
inline Error Reader::audit(IO io, Selection &s) {
  auto err = s.verify(io);
  if (err != Error::ok)
    return err;
  uint32_t hashes[Files];
  auto files = reinterpret_cast<samples::File *>(s.image + 32);
  for (unsigned i = 0; i < s.header().files; ++i) {
    uint32_t crc = ~0u;
    for (uint32_t at = 0; at < files[i].size;) {
      if (!io.current(s.generation))
        return Error::cancelled;
      unsigned n = std::min<unsigned>(Chunk, files[i].size - at);
      if (!s.read(io, {i, unsigned(at), n}, scratch))
        return Error::io;
      crc = samples::update(crc, scratch, n);
      at += n;
    }
    hashes[i] = ~crc;
    if (s.sealed && hashes[i] != files[i].crc)
      return Error::changed;
  }
  err = s.verify(io);
  if (err == Error::ok && !s.sealed) {
    for (unsigned i = 0; i < s.header().files; ++i)
      files[i].crc = hashes[i];
    reinterpret_cast<samples::Header *>(s.image)->crc =
        ~samples::update(~0u, s.image + 12, s.bytes - 12);
    s.sealed = true;
  }
  return err;
}
} // namespace r134
