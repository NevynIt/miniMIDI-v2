#pragma once
#include <sampler/player.hpp>

// One read-only mount, one I/O owner. All paths are relative to its root.
// Keep both the image and the Player at stable addresses until voices retire.
namespace r134 {
constexpr unsigned Path = 1024, Files = 64, Regions = samples::Cache::MaxStarts,
                   Image = 16384, Chunk = samples::PageBytes;
enum class Error : uint8_t {
  ok,
  cancelled,
  path,
  missing,
  changed,
  io,
  malformed,
  unsupported,
  limit,
  ordinal,
  empty
};
inline const char *reason(Error e) {
  switch (e) {
  case Error::ok:
    return "ready";
  case Error::cancelled:
    return "cancelled";
  case Error::path:
    return "unsafe or long path";
  case Error::missing:
    return "source missing";
  case Error::changed:
    return "source changed";
  case Error::io:
    return "short or failed read";
  case Error::malformed:
    return "invalid data";
  case Error::unsupported:
    return "unsupported format";
  case Error::limit:
    return "selection too large";
  case Error::ordinal:
    return "preset out of range";
  case Error::empty:
    return "no playable zones";
  }
  return "unknown";
}
enum Warning : unsigned {
  modulation = 1,
  generator = 2,
  precision = 4,
  effects = 8,
  attribute = 16,
  loop = 32,
  reduced = 64,
  clipped = 128
};
struct Stamp {
  uint32_t size, revision;
  bool operator==(Stamp b) const {
    return size == b.size && revision == b.revision;
  }
};
struct IO {
  void *ctx;
  bool (*stat)(void *, const char *, Stamp &);
  bool (*read)(void *, const char *, uint32_t, uint8_t *, unsigned);
  bool (*alive)(void *, uint32_t); // loader cancellation / pump, optional
  bool current(uint32_t generation) const {
    return !alive || alive(ctx, generation);
  }
};
struct Info {
  char title[64];
  uint16_t bank, program;
  uint32_t count;
};
inline bool suffix(const char *s, const char *ext) {
  size_t n = strlen(s), k = strlen(ext);
  if (n < k)
    return false;
  s += n - k;
  while (*ext) {
    char c = *s++;
    if ((c >= 'A' && c <= 'Z' ? c + 32 : c) != *ext++)
      return false;
  }
  return true;
}
inline bool validPath(const char *s) {
  if (!s || !*s)
    return false;
  const char *part = s;
  for (unsigned i = 0; i < Path; ++i) {
    auto c = uint8_t(s[i]);
    if (!c || c == '/') {
      if (s + i == part || s[i - 1] == '.' || s[i - 1] == ' ')
        return false;
      if (!c)
        return true;
      part = s + i + 1;
    } else if (c < 32 || strchr(":\\*?\"<>|", c))
      return false;
  }
  return false;
}
struct Selection {
  alignas(4) uint8_t image[Image];
  char path[Path];
  Stamp source, files[Files];
  Info info;
  uint32_t generation, ordinal;
  unsigned warnings, zones, bytes;
  const samples::Header &header() const {
    return *reinterpret_cast<const samples::Header *>(image);
  }
  const char *name(unsigned i) const {
    auto f = reinterpret_cast<const samples::File *>(image +
                                                     sizeof(samples::Header));
    return reinterpret_cast<const char *>(image + f[i].name);
  }
  // Before publication, from the loader. Never use a requested preset's
  // cancellation token to reject a refill for an older, still sounding slot.
  Error verify(IO io) const {
    if (!bytes)
      return Error::empty;
    for (unsigned i = 0; i <= header().files; ++i) {
      if (!io.current(generation))
        return Error::cancelled;
      Stamp s;
      if (!io.stat(io.ctx, i ? name(i - 1) : path, s))
        return Error::missing;
      if (!(s == (i ? files[i - 1] : source)))
        return Error::changed;
    }
    return io.current(generation) ? Error::ok : Error::cancelled;
  }
  bool read(IO io, samples::Request q, uint8_t *out) const {
    if (!bytes || !out || q.file >= header().files || !q.size || q.size > Chunk)
      return false;
    Stamp expected = files[q.file], now;
    return q.offset <= expected.size && q.size <= expected.size - q.offset &&
           io.stat(io.ctx, name(q.file), now) && now == expected &&
           io.read(io.ctx, name(q.file), q.offset, out, q.size);
  }
};
struct Reader {
  // Public entry points are defined in reader.hpp. Use static storage.
  unsigned reads{}, transferred{};
  uint8_t lo = 0, hi = 127; // optional inclusive keyboard window
  Error page(IO, const char *, unsigned first, uint32_t generation, Info *items,
             unsigned capacity, unsigned &written);
  Error describe(IO, const char *, unsigned ordinal, uint32_t generation,
                 Info &);
  Error load(IO, const char *, unsigned ordinal, uint32_t generation,
             Selection &inactive);
  alignas(8) uint8_t scratch[24576];
};
inline Error prime(IO io, const Selection &s, samples::Player &p,
                   unsigned rolling = 6) {
  if (rolling < 2 || rolling >= R12_PAGES)
    return Error::limit;
  if (!s.bytes || !p.load(s.image, s.bytes))
    return Error::malformed;
  if (!p.cache.prime(p.index, rolling, [&](samples::Request q, uint8_t *dst) {
        return io.current(s.generation) && s.read(io, q, dst);
      }))
    return io.current(s.generation) ? Error::io : Error::cancelled;
  if (p.cache.startCount != s.zones)
    return Error::limit;
#ifdef R14
  p.cache.setGrid(p.index, true);
#endif
  p.lookahead = rolling - 1;
  return s.verify(io);
}
} // namespace r134
