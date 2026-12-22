#pragma once
// Included by reader.hpp. SoundFont 2.04 hydra. Follow only the selected
// phdr -> pbag -> inst -> ibag -> shdr links, never walk the sample pool.
namespace r134::detail {
struct Operators {
  uint64_t used = 0;
  int16_t v[61]{};
  bool has(unsigned id) const { return (used >> id) & 1; }
  int get(unsigned id, int initial = 0) const {
    return has(id) ? v[id] : initial;
  }
};
struct SF {
  Job &j;
  static constexpr unsigned width[] = {2, 38, 4, 4, 22, 4, 4, 46, 10, 10};
  unsigned rows(Part id) const { return j.part[id].size / width[id]; }
  bool row(Part id, unsigned i, uint8_t *b, unsigned n = 1) {
    if (i >= rows(id) || n > rows(id) - i)
      return j.fail();
    return j.get(0, j.part[id].at + i * width[id], b, n * width[id]);
  }
  template <class Emit>
  bool bags(Part table, unsigned a, unsigned b, Emit emit) {
    bool preset = table == pbag;
    Part gen = preset ? pgen : igen, mod = preset ? pmod : imod;
    unsigned link = preset ? 41 : 53;
    if (a > b || b >= rows(table))
      return j.fail();
    Operators global;
    for (auto k = a; k < b; ++k) {
      uint8_t rec[8];
      if (!j.step() || !row(table, k, rec, 2))
        return false;
      unsigned begin = u16(rec), end = u16(rec + 4);
      unsigned m = u16(rec + 2), last = u16(rec + 6);
      if (begin > end || end > rows(gen) || m > last || last > rows(mod))
        return j.fail();
      if (m < last)
        j.s->warnings |= modulation;
      Operators zone = global;
      for (unsigned g = begin; g < end; ++g) {
        if (!j.step() || !row(gen, g, rec))
          return false;
        unsigned id = u16(rec);
        switch (id) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 4:
        case 12:
        case 45:
        case 50:
        case 54:
        case 58:
          if (preset) {
            j.s->warnings |= generator;
            continue;
          }
          break;
        case 17:
        case 34:
        case 36:
        case 37:
        case 38:
        case 43:
        case 44:
        case 48:
        case 51:
        case 52:
          break;
        case 41:
        case 53:
          if (id != link || g + 1 != end)
            return j.fail();
          break;
        default:
          j.s->warnings |= generator;
          continue;
        }
        zone.used |= uint64_t(1) << id;
        zone.v[id] = int16_t(u16(rec + 2));
      }
      if (!zone.has(link)) {
        if (k != a)
          return j.fail();
        global = zone;
      } else if (!emit(zone))
        return false;
    }
    return true;
  }
  bool region(const Operators &p, const Operators &g) {
    Region z{};
    auto range = [&](int id, uint8_t &lo, uint8_t &hi) {
      auto a = uint16_t(p.get(id, 0x7f00)), b = uint16_t(g.get(id, 0x7f00));
      if ((a | b) & 0x8080 || (a & 255) > (a >> 8) || (b & 255) > (b >> 8))
        return j.fail();
      lo = std::max(a & 255, b & 255);
      hi = std::min(a >> 8, b >> 8);
      return true;
    };
    if (!range(43, z.lo, z.hi) || !range(44, z.low, z.high))
      return false;
    if (!j.window(z))
      return true;
    uint8_t h[46];
    unsigned sample = uint16_t(g.get(53));
    if (sample + 1 >= rows(shdr) || !row(shdr, sample, h))
      return j.fail();
    unsigned type = u16(h + 44), link = u16(h + 42);
    if (type != 1 && type != 2 && type != 4 && type != 8)
      return j.fail(Error::unsupported);
    if (type != 1 && link + 1 >= rows(shdr))
      return j.fail();
    auto point = [&](int at, int op, int coarse) {
      return int64_t(u32(h + at)) + g.get(op) + 32768LL * g.get(coarse);
    };
    auto start = point(20, 0, 4), stop = point(24, 1, 12);
    if (start < 0 || start >= stop || stop > rows(smpl))
      return j.fail();
    z.offset = j.part[smpl].at + start * 2;
    z.frames = stop - start;
    z.rate = u32(h + 36);
    z.channels = 1;
    z.bits = 16;
    int root = g.get(58, h[40] == 255 ? 60 : h[40]);
    if (root < 0 || root > 127)
      return j.fail();
    z.root = root;
    z.link = type == 1 ? 65535 : link;
    z.position = z.length = 1;
    z.loop = g.get(54) & 3;
    if (z.loop == 2)
      z.loop = 0;
    if (z.loop) {
      auto a = point(28, 2, 45), b = point(32, 3, 50);
      if (a < start || b > stop || a >= b) {
        j.s->warnings |= loop | reduced;
        return true;
      }
      z.begin = a - start;
      z.end = b - start;
    }
    auto total = [&](int id, int v = 0) { return p.get(id) + g.get(id, v); };
    auto seconds = [&](int id) {
      int v = total(id, -12000);
      return v <= -32768 ? 0. : std::exp2(v / 1200.);
    };
    return j.push(z, total(51) * 100 + total(52) + int8_t(h[41]),
                  db(-total(48) / 10.),
                  total(17, type == 4   ? -500
                            : type == 2 ? 500
                                        : 0) /
                      500.,
                  seconds(34), seconds(36), db(-std::max(0, total(37)) / 10.),
                  seconds(38));
  }
  bool preset(const uint8_t *h) {
    return bags(pbag, u16(h + 24), u16(h + 62), [&](const Operators &p) {
      uint8_t rec[44];
      if (!row(inst, uint16_t(p.get(41)), rec, 2))
        return false;
      return bags(ibag, u16(rec + 20), u16(rec + 42),
                  [&](const Operators &g) { return region(p, g); });
    });
  }
};
inline bool Job::soundfont(unsigned first, Info *items, unsigned capacity,
                           unsigned &written) {
  SF sf{*this};
  if (!riff(0, true))
    return false;
  for (unsigned id = smpl; id <= imod; ++id)
    if ((id <= shdr && !part[id].size) || part[id].size % sf.width[id])
      return fail();
  unsigned total = sf.rows(phdr) - 1;
  if (first >= total)
    return fail(Error::ordinal);
  written = std::min(capacity, total - first);
  for (unsigned i = 0; i < written; ++i) {
    uint8_t h[76];
    if (!step() || !sf.row(phdr, first + i, h, 2))
      return false;
    Info &info = items[i];
    info = {};
    info.count = total;
    info.bank = u16(h + 22);
    info.program = u16(h + 20);
    title(info, reinterpret_cast<const char *>(h), 20);
    if (s && !sf.preset(h))
      return false;
  }
  return true;
}
} // namespace r134::detail
