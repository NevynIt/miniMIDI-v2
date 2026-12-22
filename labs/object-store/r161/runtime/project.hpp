#pragma once
#include "crc161.hpp"
#include <cstring>

// MMP1. All offsets are relative to one project. Single storage owner.
namespace mm161 {
constexpr unsigned Header = 1024, MaxEntries = 20, Chunk = 2048;
enum class Status {
  ok,
  badImage,
  missing,
  lost,
  io,
  full,
  badName,
  duplicate,
  busy,
  memory,
  format,
  bandwidth,
  underrun
};
inline const char *reason(Status s) {
  switch (s) {
  case Status::ok:
    return "ready";
  case Status::badImage:
    return "invalid directory or checksum";
  case Status::missing:
    return "asset absent";
  case Status::lost:
    return "media changed";
  case Status::io:
    return "incomplete I/O";
  case Status::full:
    return "project capacity exceeded";
  case Status::badName:
    return "invalid relative path";
  case Status::duplicate:
    return "duplicate section";
  case Status::busy:
    return "release current voice first";
  case Status::memory:
    return "stream memory budget exceeded";
  case Status::format:
    return "requires mono or stereo PCM16 WAV";
  case Status::bandwidth:
    return "note exceeds stream budget";
  case Status::underrun:
    return "sample page late";
  }
  return "unknown";
}
inline uint32_t le(const uint8_t *p) {
  return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) |
         (uint32_t(p[3]) << 24);
}
inline void put(uint8_t *p, uint32_t v) {
  for (unsigned i = 0; i < 4; i++)
    p[i] = uint8_t(v >> (8 * i));
}
inline bool safeName(const char *name) {
  if (!name)
    return false;
  unsigned run = 0;
  for (unsigned i = 0; i < 36; i++) {
    char c = name[i];
    if (!c)
      return run != 0;
    if (c == '/') {
      if (!run)
        return false;
      run = 0;
      continue;
    }
    if (!(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') &&
        !(c >= '0' && c <= '9') && c != '_' && c != '-' && !(c == '.' && run))
      return false;
    ++run;
  }
  return false;
}
struct Source {
  void *ctx{};
  uint32_t size{}, epoch{};
  uint32_t (*session)(void *){};
  bool (*get)(void *, uint32_t, uint8_t *, unsigned){};
  const uint8_t *memory{};
  bool live() const {
    return memory || (get && epoch && session && session(ctx) == epoch);
  }
  bool read(uint32_t pos, void *out, unsigned n) const {
    if (pos > size || n > size - pos || (!out && n) || !live())
      return false;
    auto p = static_cast<uint8_t *>(out);
    while (n) {
      unsigned k = n > Chunk ? Chunk : n;
      if (memory)
        memcpy(p, memory + pos, k);
      else if (!get(ctx, pos, p, k) || !live())
        return false;
      n -= k;
      p += k;
      pos += k;
    }
    return true;
  }
  static Source bytes(const void *p, uint32_t n) {
    Source s{};
    s.memory = static_cast<const uint8_t *>(p);
    s.size = n;
    return s;
  }
};
struct Sink {
  void *ctx{};
  uint32_t capacity{};
  bool (*write)(void *, uint32_t, const uint8_t *, unsigned){};
  bool (*sync)(void *){};
  static Sink bytes(void *p, uint32_t cap) {
    return {p, cap,
            [](void *b, uint32_t off, const uint8_t *src, unsigned n) {
              if (!b)
                return false;
              memcpy(static_cast<uint8_t *>(b) + off, src, n);
              return true;
            },
            [](void *) { return true; }};
  }
};
struct Entry {
  char name[36];
  uint32_t offset, size, crc;
};
struct Project {
private:
  Source src{};
  Entry table[MaxEntries]{};
  uint32_t n{}, length{}, serial{}, ticket{};

public:
  Project() = default;
  Project(const Project &) = delete;
  Project &operator=(const Project &) = delete;
  uint32_t version() const { return serial; }
  uint32_t bytes() const { return length; }
  uint32_t token() const { return ticket; }
  bool live() const { return serial && src.live(); }
  unsigned count() const { return n; }
  const Entry *at(unsigned i) const { return i < n ? table + i : nullptr; }
  const Entry *find(const char *name) const {
    if (!safeName(name))
      return nullptr;
    for (unsigned i = 0; i < n; ++i)
      if (!strcmp(name, table[i].name))
        return table + i;
    return nullptr;
  }
  bool read(const char *name, uint32_t pos, void *dst, unsigned len) const {
    auto e = find(name);
    return e && pos <= e->size && len <= e->size - pos &&
           src.read(e->offset + pos, dst, len);
  }
  Source source() const { return src; }
  void close() {
    serial = n = length = 0;
    src = {};
    if (ticket != UINT32_MAX)
      ++ticket;
  }
  // Validate into scratch before publishing. Failed open preserves the old
  // project.
  struct Scratch {
    uint8_t directory[Header], block[512];
  };
  Status open(Source in, Scratch &scratch, bool padded = false) {
    if (ticket == UINT32_MAX)
      return Status::full;
    auto &b = scratch.directory;
    if (!in.live())
      return Status::lost;
    if (in.size < Header)
      return Status::badImage;
    if (!in.read(0, b, Header))
      return Status::io;
    const auto total = le(b + 4), gen = le(b + 8), count = le(b + 12);
    if (memcmp(b, "MMP1", 4) || total > in.size ||
        (!padded && total != in.size) || total < Header || !gen || !count ||
        count > MaxEntries || le(b + Header - 4) != ~update(~0u, b, Header - 4))
      return Status::badImage;
    uint32_t pos = Header;
    auto &buf = scratch.block;
    for (unsigned i = 0; i < count; ++i) {
      const auto p = b + 16 + 48 * i;
      const char *name = reinterpret_cast<const char *>(p);
      unsigned len = le(p + 40);
      if (!safeName(name) || pos != le(p + 36) || !len || len > total - pos)
        return Status::badImage;
      for (unsigned j = 0; j < i; ++j)
        if (!strcmp(name, reinterpret_cast<const char *>(b + 16 + 48 * j)))
          return Status::duplicate;
      uint32_t crc = ~0u;
      while (len) {
        unsigned k = len > sizeof buf ? sizeof buf : len;
        if (!in.read(pos, buf, k))
          return in.live() ? Status::io : Status::lost;
        crc = update(crc, buf, k);
        pos += k;
        len -= k;
      }
      if (~crc != le(p + 44))
        return Status::badImage;
    }
    if (pos != total)
      return Status::badImage;
    if (!in.live())
      return Status::lost;
    for (unsigned i = 0; i < count; ++i) {
      auto p = b + 16 + 48 * i;
      auto &e = table[i];
      memcpy(e.name, p, 36);
      e.offset = le(p + 36);
      e.size = le(p + 40);
      e.crc = le(p + 44);
    }
    ++ticket;
    src = in;
    src.size = length = total;
    serial = gen;
    n = count;
    return Status::ok;
  }
  Status open(Source in, bool padded = false) {
    Scratch scratch;
    return open(in, scratch, padded);
  }
  Status open(const void *p, uint32_t size) {
    return open(Source::bytes(p, size));
  }
};
struct Builder {
private:
  Sink dest;
  uint8_t h[Header]{};
  unsigned count = 0;
  uint32_t end = Header;
  bool finished = false;
  bool fail(Status s) {
    status = s;
    return false;
  }

public:
  Status status = Status::ok;
  explicit Builder(Sink out, uint32_t generation = 1) : dest(out) {
    memcpy(h, "MMP1", 4);
    put(h + 8, generation);
    if (!generation || !dest.write || !dest.sync || out.capacity < Header)
      status = Status::full;
  }
  Builder(void *p, uint32_t n, uint32_t generation = 1)
      : Builder(Sink::bytes(p, n), generation) {}
  bool add(const char *name, Source src, uint32_t pos, uint32_t len) {
    if (status != Status::ok || finished)
      return false;
    if (!safeName(name))
      return fail(Status::badName);
    if (!len || pos > src.size || len > src.size - pos)
      return fail(Status::badImage);
    if (len > dest.capacity - end || count == MaxEntries)
      return fail(Status::full);
    for (unsigned i = 0; i < count; ++i)
      if (!strcmp(name, reinterpret_cast<char *>(h + 16 + 48 * i)))
        return fail(Status::duplicate);
    auto p = h + 16 + count * 48;
    memcpy(p, name, strlen(name));
    put(p + 36, end);
    put(p + 40, len);
    uint32_t crc = ~0u;
    uint8_t buf[512];
    while (len) {
      unsigned k = len > sizeof buf ? sizeof buf : len;
      if (!src.read(pos, buf, k) || !dest.write(dest.ctx, end, buf, k))
        return fail(Status::io);
      crc = update(crc, buf, k);
      pos += k;
      end += k;
      len -= k;
    }
    put(p + 44, ~crc);
    ++count;
    return true;
  }
  bool add(const char *name, const void *bytes, uint32_t len) {
    return add(name, Source::bytes(bytes, len), 0, len);
  }
  bool copy(const Project &p, const char *name) {
    auto e = p.find(name);
    return e ? add(name, p.source(), e->offset, e->size)
             : fail(Status::missing);
  }
  uint32_t finish() {
    if (!count || status != Status::ok || finished)
      return 0;
    finished = true;
    put(h + 4, end);
    put(h + 12, count);
    put(h + Header - 4, ~update(~0u, h, Header - 4));
    if (!dest.sync(dest.ctx) || !dest.write(dest.ctx, 0, h, Header) ||
        !dest.sync(dest.ctx)) {
      fail(Status::io);
      return 0;
    }
    return end;
  }
};
// Choose the newest intact generation. A transient I/O failure is not proof
// that an older generation should overwrite the newer one.
inline Status recover(Project &result, Source a, Source b, int &selected) {
  Project x, y;
  auto s = x.open(a, true), t = y.open(b, true);
  if (s == Status::io || t == Status::io)
    return Status::io;
  if (s == Status::lost || t == Status::lost)
    return Status::lost;
  if (!x.version() && !y.version())
    return Status::badImage;
  bool second = y.version() > x.version();
  auto ok = result.open(second ? b : a, true);
  if (ok == Status::ok)
    selected = second;
  return ok;
}
} // namespace mm161
