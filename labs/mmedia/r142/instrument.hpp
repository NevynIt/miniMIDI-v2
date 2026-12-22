#pragma once
#include "adapter.hpp"
#include "loop.hpp"

// General selected-preset path. The destination owns a separate fresh folder
// and must reject duplicates, short writes and publication after failure.
namespace r142 {
struct Options {
  unsigned steps = 12, highest = 24, down = 0;
  bool mono = false;
};
struct Instrument {
  struct Row {
    uint8_t source, step, lo, hi, file;
  };
  Row rows[32];
  unsigned count = 0, files = 0, bytes = 0, xml = 0, low = 128, high = 0,
           done = 0;
  bool planned = false;
  unsigned selection = 0, generation = 0;
  Options options{};
  static Form input(const samples::Region &z) {
    return {z.offset, z.frames, z.rate, z.bits, z.channels};
  }
  Target target(unsigned step) const {
    return {step / 12, options.down, options.mono, bool(step % 12)};
  }
  static constexpr char opening[] = "<DecentSampler>\n <groups><group>\n";
  static constexpr char closing[] = " </group></groups>\n</DecentSampler>\n";
  // No locale or printf floating point code. Eight decimal places are
  // enough to round-trip R12's integer envelopes, pan and gain.
  struct Text {
    uint8_t *p;
    unsigned size = 0;
    void put(char c) {
      if (p && size < 512)
        p[size] = uint8_t(c);
      size++;
    }
    void str(const char *s) {
      while (*s)
        put(*s++);
    }
    void number(unsigned v) {
      char buf[10];
      unsigned n = 0;
      do {
        buf[n++] = char('0' + v % 10);
        v /= 10;
      } while (v);
      while (n)
        put(buf[--n]);
    }
    void attr(const char *label, int v, unsigned d = 1) {
      str(" ");
      str(label);
      str("=\"");
      if (v < 0) {
        put('-');
        v = -v;
      }
      unsigned a = unsigned(v) / d;
      unsigned f =
          unsigned((uint64_t(unsigned(v) % d) * 100000000 + d / 2) / d);
      number(a);
      if (f) {
        put('.');
        for (unsigned scale = 10000000; scale && f; scale /= 10) {
          put(char('0' + f / scale));
          f %= scale;
        }
      }
      put('"');
    }
    void file(unsigned id) {
      str("Waves/Level");
      if (id < 10)
        put('0');
      number(id);
      str(".wav");
    }
  };
  unsigned line(uint8_t *dst, const samples::Region &z, Row r) const {
    Text x{dst};
    x.str("   <sample path=\"");
    x.file(r.file);
    x.put('"');
    x.attr("rootNote", z.root + r.step);
    x.attr("loNote", r.lo);
    x.attr("hiNote", r.hi);
    x.attr("loVel", z.low);
    x.attr("hiVel", z.high);
    x.attr("volume", z.gain, 4096);
    x.attr("pan", 100 * int(z.pan), 127);
    x.attr("tuning", z.cents, 100);
    x.attr("ampEnvAttack", z.attack, 1000);
    x.attr("ampEnvDecay", z.decay, 1000);
    x.attr("ampEnvSustain", z.sustain, 32767);
    x.attr("ampEnvRelease", z.release, 1000);
    if (z.loop) {
      unsigned div = 1u << (r.step / 12 + options.down);
      x.str(" loopEnabled=\"true\"");
      x.attr("loopStart", int(z.begin / div));
      x.attr("loopEnd", int(z.end / div - 1));
      x.str(z.loop == 1 ? " loopDuringRelease=\"true\""
                        : " loopDuringRelease=\"false\"");
    }
    if (z.trigger & 1)
      x.str(" trigger=\"release\"");
    if (z.length > 1 || (z.trigger & 2)) {
      x.str(z.trigger & 2 ? " seqMode=\"random\"" : " seqMode=\"round_robin\"");
      x.attr("seqLength", z.length);
      x.attr("seqPosition", z.position);
    }
    x.str("/>\n");
    return x.size;
  }
  r134::Error preview(const r134::Selection &s, Options choice) {
    using E = r134::Error;
    selection = generation = bytes = files = done = count = high = 0;
    low = 128;
    planned = false;
    options = choice;
    if ((s.warnings & ~r134::precision) || choice.down > 2 ||
        (choice.steps != 6 && choice.steps != 12) || choice.highest > 24 ||
        choice.highest % choice.steps)
      return E::unsupported;
    samples::Index index;
    if (s.bytes > r134::Image || !index.open(s.image, s.bytes) ||
        s.zones != index.head->zones || s.zones > 32)
      return E::malformed;
    xml = sizeof opening + sizeof closing - 2;
    for (unsigned i = 0; i < s.zones; i++) {
      const auto &z = index.zones[i];
      low = std::min(low, unsigned(z.lo));
      high = std::max(high, unsigned(z.hi));
      for (unsigned step = 0; step <= choice.highest && z.root + step <= 127;
           step += choice.steps) {
        unsigned lo =
            step ? std::max(unsigned(z.lo), z.root + step - choice.steps + 1)
                 : z.lo;
        unsigned hi =
            step == choice.highest || z.root + step + choice.steps > 127
                ? z.hi
                : std::min(unsigned(z.hi), z.root + step);
        if (lo > hi)
          continue;
        if (count == 32)
          return E::limit;
        auto t = target(step);
        auto b = layout(input(z), t);
        if (!b.bytes || !aligned(z.begin, z.end, t))
          return E::unsupported;
        unsigned id = 0;
        for (unsigned j = 0; j < count; j++) {
          auto r = rows[j];
          const auto &a = index.zones[r.source];
          if (step == r.step && a.file == z.file && a.offset == z.offset &&
              a.frames == z.frames && a.bits == z.bits &&
              a.channels == z.channels && a.rate == z.rate &&
              a.begin == z.begin && a.end == z.end) {
            id = r.file;
            break;
          }
        }
        if (!id) {
          if (files >= 23 || bytes > UINT32_MAX - b.bytes)
            return E::limit;
          id = ++files;
          bytes += b.bytes;
        }
        Row row{uint8_t(i), uint8_t(step), uint8_t(lo), uint8_t(hi),
                uint8_t(id)};
        unsigned n = line(nullptr, z, row);
        if (n > 512)
          return E::limit;
        xml += n;
        rows[count++] = row;
      }
    }
    if (!count || bytes > UINT32_MAX - xml)
      return E::limit;
    bytes += xml;
    selection = s.header().crc;
    generation = s.generation;
    planned = true;
    return E::ok;
  }
  template <class Sink, class Service>
  bool prepare(const r134::Selection &s, r134::IO io, Prepare &work,
               unsigned budget, Sink &sink, Service service) {
    done = 0;
    if (!planned || !count || !bytes || bytes > budget ||
        s.generation != generation || s.verify(io) != r134::Error::ok ||
        selection != s.header().crc)
      return false;
    samples::Index index;
    if (!index.open(s.image, s.bytes))
      return false;
    auto write = [&](const uint8_t *p, unsigned n) {
      if (!n || n > 2048 || !service() || !sink.write(p, n))
        return false;
      done += n;
      return true;
    };
    unsigned complete = 0;
    for (unsigned i = 0; i < count; i++) {
      auto row = rows[i];
      if (row.file <= complete)
        continue;
      auto &z = index.zones[row.source];
      auto t = target(row.step);
      Text path{work.output};
      path.file(row.file);
      path.put(0);
      if (!service() ||
          !sink.create(reinterpret_cast<const char *>(work.output),
                       layout(input(z), t).bytes))
        return false;
      auto read = [&](unsigned off, uint8_t *p, unsigned n) {
        return io.current(generation) && s.read(io, {z.file, off, n}, p);
      };
      if (!window(work, input(z), t, z.begin, z.end, read, write, service) ||
          work.clipped || !service() || !sink.finish())
        return false;
      complete++;
    }
    if (complete != files || !service() || s.verify(io) != r134::Error::ok ||
        !sink.create("Prepared.dspreset", xml) ||
        !write(reinterpret_cast<const uint8_t *>(opening), sizeof opening - 1))
      return false;
    for (unsigned i = 0; i < count; i++) {
      auto row = rows[i];
      if (!write(work.output, line(work.output, index.zones[row.source], row)))
        return false;
    }
    return write(reinterpret_cast<const uint8_t *>(closing),
                 sizeof closing - 1) &&
           done == bytes && service() && sink.finish();
  }
};
} // namespace r142
