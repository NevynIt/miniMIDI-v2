#include "audio.hpp"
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
    auto result = reader.load(io, path.c_str(), preset, generation, s);
    if (result != Error::ok)
      fprintf(stderr, "reference %u error %s\n", i, reason(result));
    assert(result == Error::ok && !s.sealed);
    assert(!strcmp(info.title, s.info.title) && info.count == s.info.count);
    assert(s.warnings == (i == 11 ? unsigned(effects) : 0u));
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
  assert(i == 13);
}
struct Run {
  uint32_t crc;
  unsigned reads, bytes, missing;
};
static Run bench(const char *path, unsigned ordinal, unsigned key,
                 unsigned latency, unsigned outage = 0) {
  host = {};
  Stage stage;
  assert(a.prepare(reader, io, path, ordinal, generation) == Error::ok);
  assert(stage.activate(a, generation));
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
  unsigned due = 0, first = ~0u, late = 0, after = 0, errors = 0;
  uint32_t state = ~0u;
  bool busy = false;
  // One storage transfer in flight. All completions (even a short final
  // page) cost the full requested latency. No time passes inside render.
  for (unsigned ms = 0; ms < 4000; ms++) {
    if (ms == 0)
      stage.note(key, 99);
    if (!strcmp(s.info.title, "Lantern")) {
      if (ms == 68)
        stage.note(key + 4, 110);
      if (ms == 132)
        stage.note(key + 7, 93);
      if (ms == 200)
        stage.sustain(true);
      if (ms == 310) {
        stage.off(key);
        stage.off(key + 4);
        stage.off(key + 7);
      }
      if (ms == 3200)
        stage.sustain(false);
    } else if (!strcmp(s.info.title, "Wood") ||
               !strcmp(s.info.title, "Switch")) {
      if (ms && ms < 500 && ms % 40 == 0)
        stage.note(ms % 120 ? 60 : 59, ms % 80 ? 79 : 104);
      if (ms == 500)
        stage.panic();
    } else if (ms == 3600)
      stage.off(key);
    for (int guard = 0; guard < 16; ++guard) {
      if (!busy && p.request()) {
        busy = true;
        due = ms + latency;
      }
      if (!busy || ms < due)
        break;
      auto q = p.cache.request;
      host.fail = outage && ms >= 630 && ms < 630 + outage;
      if (!s.read(io, q, scratch)) {
        assert(host.fail);
        errors++;
        due = ms + max(latency, 1u);
        break;
      }
      assert(!a.supply(generation - 1, q, scratch));
      assert(a.supply(generation, q, scratch));
      if (ms >= 1000)
        ++late;
      busy = false;
    }
    int16_t l[48], r[48];
    stage.render48(l, r);
    state = channelCrc(channelCrc(state, l, 48), r, 48);
    for (unsigned j = 0; j < 48; ++j)
      if (l[j] || r[j]) {
        first = min(first, ms * 48 + j);
        if (ms > 2000)
          ++after;
      }
  }
  assert(first < 48 && !p.active() && !p.stats.clipped);
  assert(!outage || (errors && after));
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
int main() {
  setbuf(stdout, nullptr);
  printf("host sizes Reader %zu Selection %zu Player %zu Stage %zu\n",
         sizeof(Reader), sizeof(Selection), sizeof(samples::Player),
         sizeof(Stage));
  compare();
  timing();
}
