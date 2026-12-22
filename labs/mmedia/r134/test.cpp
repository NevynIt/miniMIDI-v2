#include "rehearsal.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <string>
#include <sys/stat.h>
#include <vector>
using namespace r134;
using namespace std;
static Reader reader;
static Slot a, b;
static uint8_t scratch[Chunk];
static constexpr uint32_t generation = 134;
struct Host {
  unsigned reads{}, bytes{}, pieces{}, revision = 1, cancelAt = ~0u,
                                       damageAt = ~0u;
  bool fail{}, flip{};
  string absent;
  static bool current(void *ctx, uint32_t) {
    auto &m = *static_cast<Host *>(ctx);
    return m.reads < m.cancelAt;
  }
  static bool statFile(void *ctx, const char *path, Stamp &out) {
    auto &m = *static_cast<Host *>(ctx);
    struct stat st {};
    if (m.absent == path || stat(path, &st) || !S_ISREG(st.st_mode) ||
        st.st_size > UINT32_MAX)
      return false;
    out = {uint32_t(st.st_size), m.revision};
    return true;
  }
  static bool readFile(void *ctx, const char *path, uint32_t offset,
                       uint8_t *dst, unsigned n) {
    auto &m = *static_cast<Host *>(ctx);
    assert(validPath(path) && n && n <= Chunk);
    if (m.fail)
      return false;
    FILE *f = fopen(path, "rb");
    if (!f)
      return false;
    assert(!fseek(f, offset, SEEK_SET));
    if (++m.reads == m.damageAt)
      ++m.revision;
    m.bytes += n;
    for (unsigned i = 0; i < n;) {
      auto k = min(n - i, 13u + (++m.pieces * 107u) % 713);
      assert(fread(dst + i, 1, k, f) == k);
      i += k;
    }
    if (m.flip && suffix(path, ".wav") && offset <= 96 && offset + n > 96)
      dst[96 - offset] ^= 1;
    fclose(f);
    return true;
  }
  IO io() { return {this, statFile, readFile, current}; }
};
static Host host;
static IO io = host.io();
static string contents(const string &path) {
  ifstream f(path, ios::binary);
  assert(f);
  return {istreambuf_iterator<char>(f), {}};
}
static uint32_t channelCrc(uint32_t state, const int16_t *p, unsigned frames) {
  return samples::update(state, reinterpret_cast<const uint8_t *>(p),
                         frames * 2);
}
static void compare() {
  ifstream input("cases");
  string path;
  unsigned i = 0;
  while (getline(input, path)) {
    unsigned preset, blocks, crc, attacks, releases, peak, n;
    input >> preset >> blocks >> crc >> attacks >> releases >> peak >> n;
    struct Event {
      unsigned at, status, key, value;
    };
    vector<Event> events(n);
    for (auto &e : events)
      input >> e.at >> e.status >> e.key >> e.value;
    input.get();
    Info info;
    auto &s = a.s;
    assert(reader.describe(io, path.c_str(), preset, generation, info) ==
           Error::ok);
    bool window = path == "Window.sf2";
    if (window) {
      assert(reader.load(io, path.c_str(), preset, generation, s) ==
                 Error::limit &&
             !s.bytes);
      reader.lo = 60;
      reader.hi = 67;
    }
    auto result = reader.load(io, path.c_str(), preset, generation, s);
    reader.lo = 0;
    reader.hi = 127;
    if (result != Error::ok)
      fprintf(stderr, "reference %u error %s\n", i, reason(result));
    assert(result == Error::ok && !s.sealed);
    if (window)
      assert(s.zones == 32 && reader.reads <= 10);

    assert(!strcmp(info.title, s.info.title) && info.count == s.info.count);
    assert(s.warnings == (i == 11  ? unsigned(effects | precision)
                          : window ? unsigned(reduced)
                                   : 0u));
    auto reference = contents("ref/" + to_string(i) + ".mmi");
    assert(reader.audit(io, s) == Error::ok && s.sealed);
    assert(reference.size() == s.bytes);
    if (memcmp(s.image, reference.data(), s.bytes)) {
      for (unsigned k = 12; k < s.bytes; ++k)
        if (s.image[k] != uint8_t(reference[k]))
          fprintf(stderr, "reference %u byte %u expected %u got %u\n", i, k,
                  uint8_t(reference[k]), s.image[k]);
      abort();
    }
    auto &p = a.player;
    assert(prime(io, s, p, std::min(8, R12_PAGES - 1)) == Error::ok);
    p.limit = 12;
    uint32_t state = ~0u;
    unsigned index = 0;
    for (unsigned tick = 0; tick < blocks; tick++) {
      while (index < n && events[index].at == tick) {
        auto e = events[index++];
        if (e.status == 144)
          p.note(e.key, e.value);
        else if (e.status == 128)
          p.off(e.key);
        else
          p.sustain(e.value >= 64);
      }
      unsigned credits = 16;
      while (p.request()) {
        auto q = p.cache.request;
        assert(credits-- && s.read(io, q, scratch) &&
               p.cache.supply(scratch, q.size));
      }
      int16_t l[64], r[64];
      p.render(l, r);
      state = channelCrc(channelCrc(state, l, 64), r, 64);
    }
    printf("reference %2u %-10s regions %u metadata %u/%u MMI1 %u attacks %u "
           "releases %u peak %u CRC %08x\n",
           i, s.info.title, s.zones, reader.reads, reader.transferred, s.bytes,
           p.stats.attacks, p.stats.releases, p.stats.peakVoices, ~state);
    if (~state != crc)
      fprintf(stderr,
              "mismatch ref %u missing %u clips %u active %u expected %08x\n",
              i, p.stats.missing, p.stats.clipped, p.active(), crc);
    assert(!p.active() && !p.stats.missing && !p.stats.clipped &&
           p.stats.peakVoices == peak && ~state == crc &&
           p.stats.attacks == attacks && p.stats.releases == releases);
    ++i;
  }
  assert(i == 14);
}
struct Run {
  uint32_t crc;
  unsigned reads, bytes, missing;
};
static Run bench(const char *path, unsigned ordinal, unsigned key,
                 unsigned latency, unsigned outage = 0) {
  host = {};
  assert(a.prepare(reader, io, path, ordinal, generation) == Error::ok);
  auto &s = a.s;
  auto &p = a.player;
  p.limit = 12;
  unsigned preloads = host.reads - reader.reads,
           pinned = host.bytes - reader.transferred;
  unsigned minLoad = host.reads * latency;
  unsigned resident = 0;
  for (unsigned i = 0; i < s.zones; i++)
    resident += a.resident(i);
  host = {};
  Rehearsal run(a, latency, key);
  unsigned first = ~0u, after = 0;
  uint32_t state = ~0u;
  for (unsigned ms = 0; ms < 4000; ms++) {
    host.fail = outage && ms >= 630 && ms < 630 + outage;
    int16_t l[48], r[48];
    run.tick(io, ms, l, r);
    state = channelCrc(channelCrc(state, l, 48), r, 48);
    for (unsigned j = 0; j < 48; ++j)
      if (l[j] || r[j]) {
        first = min(first, ms * 48 + j);
        if (ms > 2000)
          ++after;
      }
  }
  assert(first < 48 && !p.active() && !p.stats.clipped);
  auto errors = run.retries, late = run.late;
  assert((!outage && !errors) || (outage && errors && after));
  assert(host.reads == run.reads && host.bytes == run.bytes);
  if ((!strcmp(s.info.title, "Dusk") || !strcmp(s.info.title, "Reed")) &&
      !outage && key == 60 && latency == 34) {
    assert(late && host.bytes > pinned && !p.stats.missing);
  }
  printf(
      "%-17s %3u %2u %3u %4u %2u %5u %u/%u %2u %3u %6u %3u %4u %6u %4u %08x\n",
      path, key, latency, outage, minLoad, preloads, pinned, resident, s.zones,
      first, host.reads, host.bytes, late, p.stats.starved, p.stats.missing,
      errors, ~state);
  return {~state, host.reads, host.bytes, p.stats.missing};
}
static void timing() {
  puts("source            key ms gap load pre bytes res onset req newBytes "
       "late starved missing fail CRC");
  const char *names[] = {"Wood.dspreset", "Switch.dspreset", "Dusk.dspreset",
                         "Lantern.dspreset"};
  for (unsigned sf = 0; sf < 2; ++sf) {
    for (unsigned k = 0; k < 4; ++k) {
      const char *file = sf ? "Light.sf2" : names[k];
      unsigned ordinal = sf ? k : 0;
      unsigned key = k == 3 ? 57 : 60;
      auto zero = bench(file, ordinal, key, 0);
      for (unsigned wait : {34, 68, 130}) {
        auto run = bench(file, ordinal, key, wait);
        if (k == 2) {
          assert(run.reads &&
                 (wait > 34 ||
                  run.bytes == 154350 - (R12_PAGES - Rolling) * Chunk));
          if (wait > 34)
            assert(run.missing && run.crc != zero.crc);
          else
            assert(!run.missing && run.crc == zero.crc);
        } else
          assert(!run.reads && !run.missing && run.crc == zero.crc);
      }
      if (k == 2) {
        auto down = bench(file, ordinal, 48, 68);
        assert(!down.missing && down.crc == bench(file, ordinal, 48, 0).crc);
        assert(bench(file, ordinal, 72, 34).missing);
        assert(bench(file, ordinal, 60, 34, 400).missing);
      }
    }
  }
  for (auto path :
       {"Keys/Reed.sf2", "Bells/Halo.dspreset", "Kit/Pocket.dspreset"}) {
    unsigned key = suffix(path, ".sf2")            ? 60
                   : suffix(path, "halo.dspreset") ? 72
                                                   : 36;
    auto zero = bench(path, 0, key, 0);
    auto slow = bench(path, 0, key, 34);
    if (R12_PAGES == 8 && key == 36) {
      assert(slow.missing && slow.crc != zero.crc);
      reader.lo = 36;
      reader.hi = 38;
      auto pair = bench(path, 0, key, 34);
      assert(a.s.warnings & reduced);
      assert(!pair.missing && pair.crc == zero.crc);
      reader.lo = 0;
      reader.hi = 127;
    } else
      assert(!slow.missing && slow.crc == zero.crc);
  }
}
static void handover() {
  host = {};
  Stage stage;
  int16_t l[48], r[48];
  assert(a.prepare(reader, io, "Light.sf2", 3, 1) == Error::ok);
  assert(stage.activate(a, 1));
  stage.note(57, 106);
  stage.sustain(true);
  stage.off(57);
  for (unsigned i = 0; i < 100; i++)
    stage.render48(l, r);
  assert(a.player.active() == 2);
  host.absent = "Waves/North.wav";
  assert(b.prepare(reader, io, "Lantern.dspreset", 0, 2) == Error::missing);
  assert(!stage.activate(b, 2) && stage.current == &a &&
         a.player.active() == 2);
  host.absent.clear();
  host.cancelAt = host.reads + 1;
  assert(b.prepare(reader, io, "Lantern.dspreset", 0, 3) == Error::cancelled);
  assert(!stage.activate(b, 3));
  host.cancelAt = ~0u;
  assert(b.prepare(reader, io, "Lantern.dspreset", 0, 4) == Error::ok);
  assert(!stage.activate(b, 5) && stage.current == &a);
  assert(b.prepare(reader, io, "Lantern.dspreset", 0, 5) == Error::ok);
  assert(stage.activate(b, 5) && !stage.retire());
  stage.note(60, 79);
  for (unsigned i = 0; i < 160; i++)
    stage.render48(l, r);
  assert(a.player.active() == 2 && b.player.active() == 2 && !stage.retire());
  stage.sustain(false);
  for (unsigned i = 0; i < 300; i++)
    stage.render48(l, r);
  assert(!a.player.active() && a.player.stats.releases == 2 &&
         b.player.active() == 2);
  assert(stage.retire() == &a);
  assert(a.prepare(reader, io, "Light.sf2", 1, 6) == Error::ok);
  assert(stage.activate(a, 6));
  stage.note(60, 80);
  stage.off(60);
  assert(!b.player.keys[60].down && a.player.keys[60].down &&
         b.player.stats.releases == 2);
  for (unsigned i = 0; i < 270; i++)
    stage.render48(l, r);
  assert(stage.retire() == &b);
  stage.note(67, 100);
  stage.render48(l, r);
  stage.panic();
  stage.render48(l, r);
  for (unsigned i = 0; i < 48; i++)
    assert(!l[i] && !r[i]);
  assert(!a.player.stats.missing && !b.player.stats.missing);
  assert(b.prepare(reader, io, "Dusk.dspreset", 0, 7) == Error::ok);
  assert(stage.activate(b, 7) && stage.retire() == &a);
  stage.note(60, 98);
  assert(b.player.request());
  auto q = b.player.cache.request;
  assert(a.prepare(reader, io, "Light.sf2", 0, 8) == Error::ok);
  assert(stage.activate(a, 8));
  stage.panic();
  assert(!stage.retire() && !b.discard(6, q));
  assert(b.discard(7, q) && !b.supply(7, q, scratch));
  assert(stage.retire() == &b);
  puts("generation, cancelled/stale loads, pedal SF2 -> DS -> SF2, old key "
       "ownership and panic passed");
}
static void failures() {
  host = {};
  auto &s = a.s;
  auto load = [&](const char *name, unsigned i = 0u) {
    auto e = reader.load(io, name, i, 7, s);
    assert(e == Error::ok || !s.bytes);
    return e;
  };
  assert(load("/bad") == Error::path && load("not here.sf2") == Error::missing);
  assert(load("Waves/Wood.wav") == Error::unsupported);
  assert(load("Many.sf2", 384) == Error::ordinal);
  assert(load("Dusk.dspreset", 1) == Error::ordinal);
  assert(load("Dusk.dspreset") == Error::ok);
  assert(reader.audit(io, s) == Error::ok);
  host.flip = true;
  assert(reader.audit(io, s) == Error::changed);
  host.flip = false;
  assert(reader.audit(io, s) == Error::ok);
  assert(!s.read(io, {5, 0, 1}, scratch) && !s.read(io, {0, ~0u, 2}, scratch) &&
         !s.read(io, {0, 0, 0}, scratch) &&
         !s.read(io, {1, 0, Chunk + 1}, scratch));
  host.damageAt = host.reads + 1;
  assert(!s.read(io, {1, 0, 2}, scratch));
  assert(s.verify(io) == Error::changed && !s.read(io, {1, 0, 2}, scratch));
  host.damageAt = host.reads + 1;
  assert(load("Light.sf2") == Error::changed);
  host.fail = true;
  assert(load("Dusk.dspreset") == Error::io);
  host.fail = false;
  assert(load("Light.sf2", 2) == Error::ok);
  host.cancelAt = host.reads + 1;
  assert(prime(io, s, a.player) == Error::cancelled);
  host.cancelAt = ~0u;
  assert(prime(io, s, a.player) == Error::ok);
  a.player.note(60, 127);
  assert(a.player.request());
  auto q = a.player.cache.request;
  assert(!a.supply(6, q, scratch));
  host.fail = true;
  assert(!s.read(io, q, scratch));
  host.fail = false;
  assert(s.read(io, q, scratch) && a.player.cache.supply(scratch, q.size));
  a.player.silence();
  reader.lo = reader.hi = 60;
  for (auto path : {"Light.sf2", "Switch.dspreset"}) {
    assert(load(path, suffix(path, ".sf2")) == Error::ok);
    assert(s.zones == 2 && (s.warnings & reduced));
    assert(a.player.load(s.image, s.bytes));
    auto z = a.player.index.zones;
    assert(z[0].lo == 60 && z[0].hi == 60 && z[1].low == 80);
    assert(z[0].matches(60, 79, false, 0, 0) &&
           !z[1].matches(60, 79, false, 0, 0) &&
           z[1].matches(60, 80, false, 0, 0));
  }
  reader.lo = 100;
  reader.hi = 120;
  assert(load("Wood.dspreset") == Error::empty);
  reader.lo = 0;
  reader.hi = 127;
  assert(!validPath("a/\xc0\xaf") && !validPath("a/\xed\xa0\x80") &&
         !validPath("bad/../Bank.sf2"));
  assert(!validPath(string(Path, 'x').c_str()) && validPath("🍊/奏.wav"));
  auto write = [](const char *path, const string &body) {
    ofstream f(path, ios::binary);
    f.write(body.data(), body.size());
    assert(f);
  };
  auto xml = [&](string body, Error expected) {
    write("fault.dspreset", body);
    auto e = load("fault.dspreset");
    if (e != expected)
      fprintf(stderr, "unexpected XML result %s expected %s\n", reason(e),
              reason(expected));
    assert(e == expected);
  };
  string prefix = "<DecentSampler><groups><group>",
         post = "</group></groups></DecentSampler>";
  string note = "<sample path='Waves/Wood.wav' ";
  for (auto path :
       {"a/../../evil.wav", "/outside.wav", "bad:drive.wav",
        "https://invalid.wav", "..\\hidden.wav", "bad/./../..//a.wav"})
    xml(prefix + "<sample path='" + path + "'/>" + post, Error::path);
  xml("<!DOCTYPE x><DecentSampler/>", Error::unsupported);
  xml("<DecentSampler><groups></DecentSampler>", Error::malformed);
  xml(prefix + "<sample path='missing.wav'/>" + post, Error::missing);
  xml(prefix + "<sample path='unsupported.flac'/>" + post, Error::empty);
  xml(prefix + note + "pan='0' pan='1'/>" + post, Error::malformed);
  xml(prefix + note + "rootNote='128'/>" + post, Error::malformed);
  xml(prefix + note + "loVel='-1'/>" + post, Error::malformed);
  xml(prefix + note + "rootNote='NaN'/>" + post, Error::malformed);
  xml(prefix + note + "start='1700'/>" + post, Error::malformed);
  xml(prefix + note + "loopEnabled='true' loopEnd='3000'/>" + post,
      Error::malformed);
  xml(prefix + note +
          "loopCrossfade='2' unknown='ok'/><sample path='skip.flac'/>" + post,
      Error::ok);
  assert(s.warnings == (attribute | loop | reduced));
  string many;
  for (unsigned i = 0; i <= Regions; ++i)
    many += note + "/>";
  xml(prefix + many + post, Error::limit);
  xml(prefix + note + "volume='-3dB'/>" + post, Error::ok);
  auto wav = contents("Waves/Wood.wav");
  wav[20] = 3;
  write("fault.wav", wav);
  xml(prefix + "<sample path='fault.wav'/>" + post, Error::unsupported);
  write("fault.wav", wav.substr(0, wav.size() - 1));
  xml(prefix + "<sample path='fault.wav'/>" + post, Error::malformed);
  string sf = contents("Light.sf2");
  auto mutate = [&](string table, unsigned offset, uint32_t bits, unsigned n,
                    Error expected) {
    auto body = sf;
    auto at = sf.find(table);
    assert(at != string::npos && at + 8 + offset + n <= sf.size());
    memcpy(body.data() + at + 8 + offset, &bits, n);
    write("fault.sf2", body);
    assert(load("fault.sf2") == expected);
  };
  mutate("phdr", 24, 0xffff, 2, Error::malformed);
  mutate("pgen", 10, 0xffff, 2, Error::malformed);
  mutate("shdr", 24, 0xffffffff, 4, Error::malformed);
  mutate("shdr", 44, 0x8001, 2, Error::unsupported);
  mutate("igen", 0, 8, 2, Error::ok);
  assert(s.warnings & generator);
  assert(load("fault.sf2", 1) == Error::ok && !s.warnings);
  write("fault.sf2", sf.substr(0, sf.size() - 1));
  assert(load("fault.sf2") == Error::malformed);
  // Compare every legal truncation of the small finished R46 preset.
  auto halo = contents("Bells/Halo.dspreset");
  for (size_t n = 0; n < halo.find("</DecentSampler>") + 16; n++) {
    write("Bells/truncated.dspreset", halo.substr(0, n));
    assert(load("Bells/truncated.dspreset") != Error::ok);
  }
  puts("stale revision, silent byte change, unavailable file, bounds, unsafe "
       "XML, warnings and capacity checks passed");
}

int main() {
  setbuf(stdout, nullptr);
  printf("host sizes Reader %zu Selection %zu Player %zu Stage %zu\n",
         sizeof(Reader), sizeof(Selection), sizeof(samples::Player),
         sizeof(Stage));
  compare();
  timing();
  handover();
  failures();
}
