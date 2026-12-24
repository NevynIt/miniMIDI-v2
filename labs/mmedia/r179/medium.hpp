#pragma once
// Include the shared player.hpp first. One foreground owner per open file.
namespace mm179 {
using U = uint32_t;
using B = uint8_t;
struct IO {
  void *ctx;
  U sizeBytes, epoch;
  U (*session)(void *);
  bool (*read)(void *, U, B *, unsigned);
  bool (*write)(void *, U, const B *, unsigned);
  bool (*sync)(void *);
};
struct Medium {
  static constexpr U MB = 1048576, capacity = 5 * MB, limit = 38 * MB;
  static constexpr U slot(U i) { return (17 + 5 * i) * MB; }
  static constexpr U marker(U i) { return 16 * MB + 32768 + i * 512; }
  IO io{};
  struct Range {
    Medium *m;
    U offset, length;
  };
  Range files[8]{};
  U bases[79]{}, sizes[79]{}, ids[3]{}, generation{}, latest{}, pinned{},
      target{};
  bool ready{}, fault{}, writing{}, degraded{};
  struct Page {
    U tag;
    alignas(4) B data[2048];
  };
#ifndef MM179_PAGES
#define MM179_PAGES 8
#endif
  static_assert(MM179_PAGES > 0);
  Page pages[MM179_PAGES]{};
  U next{}, crcTag{};
  alignas(4) B crc[512]{};
  bool live() const {
    return ready && !fault && io.session(io.ctx) == io.epoch;
  }
  bool get(U off, B *d, U n) {
    if (live() && off <= limit && n <= limit - off &&
        io.read(io.ctx, off, d, n) && live())
      return true;
    fault = true;
    return false;
  }
  bool put(U off, const B *d, U n) {
    if (live() && off >= marker(0) && off <= limit && n <= limit - off &&
        io.write && io.write(io.ctx, off, d, n) && live())
      return true;
    fault = true;
    return false;
  }
  bool flush() {
    if (live() && io.sync && io.sync(io.ctx) && live())
      return true;
    fault = true;
    return false;
  }
  static U hash(const B *b, U n) { return ~mm161::update(~0u, b, n); }
  bool cached(U off, B *d, U n) {
    if (!live() || off < 4096 || off > 32 * MB || n > 32 * MB - off)
      return false;
    while (n) {
      U tag = off & ~2047u, delta = off - tag, k = 2048 - delta;
      if (k > n)
        k = n;
      Page *page = nullptr;
      for (auto &v : pages)
        if (v.tag == tag)
          page = &v;
      if (!page) {
        page = &pages[next++ % MM179_PAGES];
        page->tag = 0;
        if (!get(tag, page->data, 2048))
          return false;
        if (tag < 16 * MB) {
          U index = (tag - 4096) / 512, table = 16 * MB + (index & ~511u);
          if (crcTag != table) {
            if (!get(table, crc, 512))
              return false;
            crcTag = table;
          }
          if (hash(page->data, 2048) != mm161::le(crc + (index & 511))) {
            fault = true;
            return false;
          }
        }
        page->tag = tag;
      }
      memcpy(d, page->data + delta, k);
      off += k;
      d += k;
      n -= k;
    }
    return true;
  }
  bool asset(unsigned i, U off, U n, B *d) {
    return i < 79 && off <= sizes[i] && n <= sizes[i] - off &&
           cached(bases[i] + off, d, n);
  }
  static bool readGM(void *c, unsigned off, unsigned n, B *d) {
    return static_cast<Medium *>(c)->asset(0, off, n, d);
  }
  static bool readPocket(void *c, unsigned off, unsigned n, B *d) {
    return static_cast<Medium *>(c)->asset(1, off, n, d);
  }
  U frames(unsigned i) const { return i < 72 ? sizes[i + 2] / 2 : 0; }
  bool word(U off, int16_t &v) {
    B b[2];
    if (!cached(off, b, 2))
      return false;
    v = int16_t(b[0] | (b[1] << 8));
    return true;
  }
  bool gm(U i, int16_t &v) {
    return i < 2882168 && word(bases[0] + 120 + i * 2, v);
  }
  bool pocket(unsigned s, U i, int16_t &v) {
    return i < frames(s) && word(bases[s + 2] + i * 2, v);
  }
  mm161::Source source(unsigned i) {
    if (i >= 8 || !files[i].length || !live())
      return {};
    return {files + i, files[i].length, io.epoch,
            [](void *c) -> U {
              auto m = static_cast<Range *>(c)->m;
              return m->live() ? m->io.epoch : 0;
            },
            [](void *c, U pos, B *d, unsigned n) {
              auto &r = *static_cast<Range *>(c);
              if (pos > r.length || n > r.length - pos)
                return false;
              return r.m->cached(r.offset + pos, d, n);
            }};
  }
  mm161::Source song(unsigned i) { return i < 5 ? source(i) : mm161::Source{}; }
  mm161::Source current() {
    pinned = latest;
    return latest < 3 ? source(5 + latest) : song(0);
  }
  bool valid(U i, U length) {
    if (!length || length > capacity)
      return false;
    files[5 + i] = {this, slot(i), length};
    mm161::Project check;
    return check.open(source(5 + i)) == mm161::Status::ok;
  }
  bool mount(IO f) {
    ready = false;
    if (!f.session || !f.read || !f.epoch || f.sizeBytes < limit)
      return false;
    io = f;
    fault = writing = degraded = false;
    ready = true;
    generation = crcTag = next = 0;
    latest = pinned = target = 3;
    for (auto &v : pages)
      v.tag = 0;
    for (auto &id : ids)
      id = 0;
    alignas(4) B h[1024];
    if (!get(0, h, sizeof h) || hash(h, 636) != 0x42154211 ||
        mm161::le(h + 636) != 0x42154211) {
      ready = false;
      return false;
    }
    for (U i = 0; i < 79; i++) {
      bases[i] = mm161::le(h + 8 * i);
      sizes[i] = mm161::le(h + 8 * i + 4);
    }
    for (U i = 0; i < 5; i++)
      files[i] = {this, bases[74 + i], sizes[74 + i]};
    for (U i = 0; i < 3; i++) {
      files[5 + i] = {};
      if (!get(marker(i), h, 512))
        return false;
      U seq = mm161::le(h + 4);
      if (!mm161::le(h) && !seq)
        continue;
      if (memcmp(h, "M179", 4) || !seq || hash(h, 12) != mm161::le(h + 12)) {
        degraded = true;
        continue;
      }
      if (seq > generation) {
        if (valid(i, mm161::le(h + 8))) {
          generation = seq;
          latest = i;
        } else
          degraded = true;
        if (fault)
          return false;
      }
    }
    return true;
  }
  mm161::Sink begin() {
    if (!live() || !io.write || !io.sync || generation == UINT32_MAX)
      return {};
    target = 0;
    while (target == latest || target == pinned)
      ++target;
    // A reused project slot must be read back from disk.
    for (auto &v : pages)
      if (v.tag >= slot(target) && v.tag < slot(target) + capacity)
        v.tag = 0;
    writing = true;
    B blank[512]{};
    if (!put(marker(target), blank, sizeof blank) || !flush())
      return {};
    return {this, capacity,
            [](void *c, U pos, const B *d, unsigned n) {
              auto &m = *static_cast<Medium *>(c);
              return m.writing && pos <= capacity && n <= capacity - pos &&
                     m.put(slot(m.target) + pos, d, n);
            },
            [](void *c) { return static_cast<Medium *>(c)->flush(); }};
  }
  bool commit(U n) {
    if (!writing)
      return false;
    writing = false;
    if (!flush() || !valid(target, n))
      return false;
    B h[512] = {'M', '1', '7', '9'};
    mm161::put(h + 4, generation + 1);
    mm161::put(h + 8, n);
    mm161::put(h + 12, hash(h, 12));
    if (!put(marker(target), h, sizeof h) || !flush())
      return false;
    ++generation;
    latest = target;
    return true;
  }
  U tape(U id, U k, bool create) {
    if (!id || k >= 1024)
      return 0;
    for (U i = 0; i < 3; i++)
      if (ids[i] == id)
        return (32 + 2 * i) * MB + 2048 * k;
    if (create && !k)
      for (U i = 0; i < 3; i++)
        if (!ids[i]) {
          ids[i] = id;
          return (32 + 2 * i) * MB;
        }
    return 0;
  }
  mm160::Store store() {
    return {this, 1024,
            [](void *c, U id, U k, B *d) {
              auto &m = *static_cast<Medium *>(c);
              U off = m.tape(id, k, false);
              return off && m.get(off, d, 2048);
            },
            [](void *c, U id, U k, const B *d) {
              auto &m = *static_cast<Medium *>(c);
              U off = m.tape(id, k, true);
              return off && m.put(off, d, 2048);
            },
            [](void *c, U) { return static_cast<Medium *>(c)->flush(); }};
  }
};
} // namespace mm179
