#include "client.hpp"
#include "paced.hpp"
#include "phrase.hpp"
#include <array>
#include <cassert>
#include <map>
#include <string>
#include <vector>
using namespace files;
using Block = std::array<uint8_t, 512>;
// Synthetic block devices. Timing values only exercise the poll/deadline logic.
struct Model : Device {
  std::map<unsigned, Block> map;
  Shield lock{};
  unsigned generation = 0, now = 0, failAt = 0, prog = 0, width = 0;
  bool inserted = true, shortRead = false, ready = false, writing = false,
       changed = false;
  unsigned fat, root, step;
  void init(bool sd, bool full = false) {
    capacity = sd ? 61951936 : 3915776;
    width = sd ? 1 : 4;
    unsigned v = sd ? 2048 : 32, span = sd ? 15117 : 239, spc = sd ? 32 : 64,
             res = sd ? 2534 : 2;
    fat = v + res;
    root = fat + 2 * span;
    step = sd ? 4 : 2;
    auto m = map[0].data();
    auto b = map[v].data();
    m[450] = sd ? 12 : 6;
    tide::le(m + 454, v);
    tide::le(m + 458, capacity - v);
    tide::le(m + 510, 0xaa55, 2);
    memcpy(b,
           "\xeb\x3c\x90"
           "TESTFAT ",
           11);
    tide::le(b + 11, 512, 2);
    b[13] = spc;
    tide::le(b + 14, res, 2);
    b[16] = 2;
    b[21] = 0xf8;
    tide::le(b + 28, v);
    tide::le(b + 32, capacity - v);
    tide::le(b + 510, 0xaa55, 2);
    if (sd) {
      tide::le(b + 36, span);
      tide::le(b + 44, 2);
      tide::le(b + 48, 1, 2);
      tide::le(b + 50, 6, 2);
      memcpy(b + 82, "FAT32   ", 8);
      auto q = map[v + 1].data();
      tide::le(q, 0x41615252);
      tide::le(q + 484, 0x61417272);
      tide::le(q + 488, 0xffffffff);
      tide::le(q + 492, 0xffffffff);
      tide::le(q + 508, 0xaa550000);
    } else {
      tide::le(b + 17, 512, 2);
      tide::le(b + 22, span, 2);
      memcpy(b + 54, "FAT16   ", 8);
    }
    for (auto start : {fat, fat + span}) {
      auto p = map[start].data();
      tide::le(p, sd ? 0xffffff8 : 0xfff8, step);
      for (unsigned j = 1; j <= 3; j++)
        tide::le(p + j * step, sd ? 0xfffffff : 0xffff, step);
      if (full)
        for (unsigned j = 4; j < span * 512 / step; j++)
          tide::le(map[start + j * step / 512].data() + j * step % 512,
                   sd ? 0xfffffff : 0xffff, step);
    }
    auto r = map[root].data();
    memcpy(r, "OLD     WAV", 11);
    r[11] = 32;
    tide::le(r + 26, 3, 2);
    tide::le(r + 28, 512);
    map[root + (sd ? 0 : 32) + spc].fill(42);
  }
  bool start() override {
    ready = inserted;
    cancelled = false;
    generation++;
    return ready;
  }
  void stop() override {
    ready = writing = false;
    generation++;
  }
  uint32_t session() override { return ready ? generation : 0; }
  bool pump() override {
    now++;
    return inserted;
  }
  uint32_t us() override { return now; }
  bool writable() override { return ready && writing; }
  bool get(uint32_t l, uint8_t *p, unsigned n) override {
    if (!ready || shortRead || l >= capacity || n > capacity - l)
      return false;
    while (n) {
      unsigned k = std::min(n, width);
      now += width == 1 ? 350 : 2000 + 8000 * k;
      for (unsigned i = 0; i < k; i++, l++, p += 512) {
        auto it = map.find(l);
        if (it == map.end())
          memset(p, 0, 512);
        else
          memcpy(p, it->second.data(), 512);
      }
      if (!poll())
        return false;
      n -= k;
    }
    return true;
  }
  bool put(uint32_t l, const uint8_t *p, unsigned n) override {
    if (!writable() || !lock.permitted(*this, l, p, n))
      return false;
    for (unsigned i = 0; i < n; ++i) {
      if (++prog == failAt)
        return false;
      now += 1500;
      memcpy(map[l + i].data(), p + 512 * i, 512);
    }
    return true;
  }
  bool flush() override {
    now += 50;
    return writable();
  }
};
static Client app;
static Phrase phrase;
static unsigned expected[8], digest;
static bool audit(Model &m, bool stage) {
  auto &v = app.v;
  assert(v.mount(m));
  bool ok = m.lock.audit(v, stage);
  v.detach();
  return ok;
}
static void run(Model &m, unsigned kind, bool load) {
  bool ok = app.run(m, kind, load, &m.lock);
  if (!ok)
    fprintf(stderr, "failed %d err=%u rows=%u last=%s\n", kind,
            unsigned(app.v.err), app.count,
            app.count ? app.rows[app.count - 1].op : "-");
  assert(ok);
  if (!expected[kind])
    expected[kind] = app.digest;
  assert(app.digest == expected[kind]);
}
static void trial(bool sd) {
  Model m;
  m.init(sd);
  m.inserted = false;
  assert(!m.start() && !app.v.mount(m));
  m.inserted = true;
  assert(m.start());
  auto original = m.map[m.root];
  m.map[m.fat + 1][3] = 10;
  assert(!audit(m, true));
  m.map[m.fat + 1][3] = 0;
  assert(audit(m, true));
  auto free = m.lock.free;
  auto &v = app.v;
  assert(v.mount(m));
  assert(!v.newFolder());
  v.detach();
  m.writing = true;
  run(m, 6, false);
  m.writing = false;
  assert(!memcmp(m.map[m.root].data(), original.data(), 32));
  assert(m.map[m.root + (sd ? 32 : 96)][0] == 42);
  assert(audit(m, false) && free - m.lock.free == m.lock.need);
  assert(!audit(m, true)); // collision
  assert(v.mount(m));
  File file;
  unsigned got = 0;
  for (auto path : {"", "/abs", "a//b", "../bad", "0:/bad", "trailing.", "a\\b",
                    "a/../b", "x/./y"})
    assert(!v.open(file, path) && v.err == Error::path);
  std::string longName(1024, 'x');
  assert(!v.open(file, longName.c_str()));
  assert(v.open(file, tide::wave));
  Sampler sampler;
  assert(sampler.bind(v));
  auto io = sampler.io();
  r134::Stamp stamp;
  assert(io.stat(io.ctx, tide::wave, stamp));
  assert(io.bound(io.ctx, tide::wave, stamp, 0, app.buf, 2048));
  Browser cursor;
  assert(v.browse(cursor));
  m.stop();
  m.start();
  assert(!v.read(file, app.buf, 10, got));
  v.detach();
  assert(v.mount(m));
  assert(!v.read(file, app.buf, 10, got) && !got && v.err == Error::changed);
  r134::Event e;
  assert(!v.next(cursor, e) &&
         !io.bound(io.ctx, tide::wave, stamp, 0, app.buf, 2048));
  assert(sampler.bind(v) &&
         !sampler.io().bound(&sampler, tide::wave, stamp, 0, app.buf, 1));
  assert(sampler.close());
  v.detach();
  assert(v.mount(m));
  assert(v.open(file, tide::wave));
  m.shortRead = true;
  assert(!v.read(file, app.buf, 2048, got) && !got);
  v.detach();
  m.shortRead = false;
  assert(v.mount(m));
  assert(v.open(file, tide::wave));
  m.cancelled = true;
  assert(!v.read(file, app.buf, 2048, got) && !got &&
         v.err == Error::cancelled);
  v.detach();
  m.cancelled = false;
  for (unsigned rep = 0; rep < repetitions; rep++)
    for (unsigned l = 0; l < 2; l++)
      for (unsigned k = 0; k < 6; k++)
        run(m, k, l);
  run(m, 7, false);
  assert(expected[6] == expected[7]);
  assert(v.mount(m));
  FILE *pcm = fopen(sd ? "sd.pcm" : "usb.pcm", "wb");
  assert(pcm);
  bool musical = phrase.play(
      v, [&](const void *p, size_t n) { assert(fwrite(p, 1, n, pcm) == n); });
  fclose(pcm);
  printf("%s FAT%u size=%u preset=%u phrase=%08x pages=%u peak=%u missed=%u "
         "err=%u\n",
         sd ? "SD" : "USB", sd ? 32 : 16, tide::bytes, tide::small, phrase.crc,
         phrase.pages, phrase.peak, phrase.miss, phrase.error);
  assert(musical);
  if (!digest)
    digest = phrase.crc;
  assert(phrase.crc == digest);
  v.detach();
  if (sd) {
    static Paced paced;
    assert(paced.play(m, 8, v, app.f[0]) && paced.refills == 768 &&
           paced.crc == 0x5979a188 && !paced.miss && !paced.underruns &&
           paced.blocks == 5462);
  }
  Model full;
  full.init(sd, true);
  assert(full.start() && !audit(full, true) && !full.prog &&
         full.lock.free == 0);
  Model cut;
  cut.init(sd);
  assert(cut.start() && audit(cut, true));
  cut.writing = true;
  cut.failAt = 128;
  assert(!app.run(cut, 6, false, &cut.lock));
  cut.stop();
  assert(cut.start());
  assert(!app.run(cut, 7, false));
  assert(v.mount(cut));
  assert(!v.open(file, tide::patch));
  v.detach();
  printf(
      "PASS no media, FAT mismatch, read-only, save, existing data, collision, "
      "paths, stale session, short read, cancel, full, interrupted\n");
}
int main() {
  setbuf(stdout, nullptr);
  trial(true);
  trial(false);
  for (unsigned i = 0; i < 8; i++)
    printf("kind=%u crc=%08x\n", i, expected[i]);
  for (unsigned k = 0; k < 2; k++) {
    auto f = fopen(k ? "Tide.dspreset" : "TIDE.WAV", "wb");
    assert(f);
    unsigned size = k ? tide::small : tide::bytes;
    for (unsigned j = 0; j < size; j += tide::burst) {
      auto n = std::min(size - j, tide::burst);
      assert(tide::generate(k, j, app.buf, n) && fwrite(app.buf, 1, n, f) == n);
    }
    fclose(f);
  }
}
