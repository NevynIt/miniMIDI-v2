#include "media.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <vector>
using namespace media241;
using V = std::vector<B>;
static V file(const char *name) {
  std::ifstream f(name, std::ios::binary);
  assert(f);
  return V(std::istreambuf_iterator<char>(f), {});
}
static void save(const char *name, const B *p, U n) {
  std::ofstream f(name, std::ios::binary);
  f.write((const char *)p, n);
  assert(f);
}
static V sf, ds, wood;
static V *lookup(const char *name) {
  if (!strcmp(name, "Light.sf2"))
    return &sf;
  if (!strcmp(name, "Wood.dspreset"))
    return &ds;
  if (!strcmp(name, "Waves/Wood.wav") && !wood.empty())
    return &wood;
  return nullptr;
}
static U reads;
static r134::IO io = {nullptr,
                      [](void *, const char *n, r134::Stamp &s) {
                        auto f = lookup(n);
                        if (!f)
                          return false;
                        s = {U(f->size()), 1};
                        return true;
                      },
                      [](void *, const char *n, U off, B *out, unsigned len) {
                        auto f = lookup(n);
                        if (!f || off > f->size() || len > f->size() - off)
                          return false;
                        memcpy(out, f->data() + off, len);
                        reads++;
                        return true;
                      },
                      nullptr};
static void trace(const char *name, Status result, U in, U bytes, U count,
                  const char *unit) {
  printf("%s,%s,%u,%u,%u,%s,%u\n", name, reason(result), in, bytes, count, unit,
         reads);
  reads = 0;
}
static r134::Reader reader;
static r134::Selection sel;
static void checkBank(const char *path, const char *label, Status expected,
                      const char *dest = nullptr) {
  auto e = instrument(reader, io, path, 0, 1, sel);
  trace(label, e, lookup(path) ? lookup(path)->size() : 0, sel.bytes,
        sel.bytes ? sel.zones : 0, "zones");
  fflush(stdout);
  assert(e == expected);
  if (dest) {
    samples::Index index;
    assert(sel.sealed && sel.zones == 1 && index.open(sel.image, sel.bytes) &&
           index.zones[0].root == 60);
    save(dest, sel.image, sel.bytes);
  } else
    assert(!sel.bytes);
}
static void banks() {
  sf = file("Light.sf2");
  ds = file("Wood.dspreset");
  wood = file("Wood.wav");
  checkBank("Light.sf2", "SoundFont", Status::ready, "sound.mmi");
  checkBank("Wood.dspreset", "Loose DS", Status::ready, "wood.mmi");
  wood.clear();
  checkBank("Wood.dspreset", "Missing WAV", Status::missing);
  sf.resize(10);
  checkBank("Light.sf2", "Short SF2", Status::malformed);
  ds.resize(8);
  checkBank("Wood.dspreset", "Short XML", Status::malformed);
  checkBank("Bank.sfz", "SFZ", Status::unsupported);
}
static B dst[8192];
static void waves() {
  for (unsigned width : {2u, 3u}) {
    for (unsigned channels : {1u, 2u}) {
      B data[192] = {};
      U n = 0;
      for (unsigned i = 0; i < 32 * channels; i++)
        pack230(data + i * width, width, int(i) * 500 - 8000);
      Asset a{{data, 32 * width * channels, 32, B(width), B(channels), LEFT230},
              48000,
              0},
          b{};
      assert(writeWave(a, dst, 4, n) == Status::limit && !n);
      assert(writeWave(a, dst, sizeof dst, n) == Status::ready);
      assert(wave({dst, n}, b) == Status::ready && b.offset == 44);
      assert(!memcmp(b.view.data, data, b.view.bytes));
      int16_t block[32]{};
      stream230 s{b.view, 0, 0, ratio230(b.rate, 48000, ONE230), 0, 0, block};
      fw_block clock{{0, 48000, FW_FRAMES}, nullptr, 0};
      auto before = reads;
      assert(pb230(&s, &clock) == 32 && before == reads);
      for (int i = 0; i < 32; i++)
        assert(block[i] == i * 500 * int(channels) - 8000);
      trace(width == 2 ? (channels == 1 ? "PCM16 mono" : "PCM16 stereo")
                       : (channels == 1 ? "PCM24 mono" : "PCM24 stereo"),
            Status::ready, n, b.view.bytes, s.pos, "frames");
      if (width == 3 && channels == 2)
        save("stereo.wav", dst, n);
      for (U j = 0; j < n; j++)
        assert(wave({dst, j}, b) != Status::ready && !b.view.data);
    }
  }
  Asset a{};
  dst[20] = 3;
  auto e = wave({dst, 236}, a);
  assert(e == Status::unsupported);
  trace("Float WAV", e, 236, 0, 0, "frames");
  dst[20] = 1;
  dst[40] = 255;
  e = wave({dst, 236}, a);
  assert(e == Status::malformed);
  trace("Bad data size", e, 236, 0, 0, "frames");
  B odd[] = {1, 2, 3};
  U n;
  Asset tiny{{odd, 3, 1, 3, 1, 0}, 44100, 0};
  assert(writeWave(tiny, dst, sizeof dst, n) == Status::ready && n == 48 &&
         wave({dst, n}, a) == Status::ready);
}
static void songs() {
  B src[] = {'M', 'T',  'h', 'd',  0,   0,    0,   6,  0, 0,   0,   1,
             0,   96,   'M', 'T',  'r', 'k',  0,   0,  0, 0,   0,   0x90,
             60,  100,  96,  60,   0,   0,    255, 81, 3, 3,   208, 144,
             0,   0xc0, 2,   0x81, 64,  0x80, 60,  0,  0, 255, 47,  0};
  src[21] = sizeof src - 22;
  Score a{}, b{};
  U n = 0;
  assert(midi({src, sizeof src}, 48000, a) == Status::ready && a.count == 5 &&
         a.entries[1].frame == 24000 && a.entries[1].midi.status == 144 &&
         a.entries[2].tempo == 250000 && a.endFrame == 48000);
  assert(writeMidi(a, dst, 2, n) == Status::limit && !n);
  assert(writeMidi(a, dst, sizeof dst, n) == Status::ready &&
         n == sizeof src + 1);
  save("score.mid", dst, n);
  assert(midi({dst, n}, 48000, b) == Status::ready && b.count == 5 &&
         b.endFrame == 48000);
  for (U j = 0; j < a.count; j++) {
    auto x = a.entries[j], y = b.entries[j];
    assert(x.tick == y.tick && x.frame == y.frame && x.tempo == y.tempo &&
           !memcmp(&x.midi, &y.midi, 3));
    fprintf(stderr, "tick %u frame %llu status %u a %u b %u tempo %u\n", x.tick,
            (unsigned long long)x.frame, x.midi.status, x.midi.a, x.midi.b,
            x.tempo);
  }
  trace("SMF0 tempo change", Status::ready, sizeof src, n, b.count, "events");
  for (U j = 0; j < sizeof src; j++)
    assert(midi({src, j}, 48000, b) != Status::ready && !b.count);
  src[9] = 1;
  auto e = midi({src, sizeof src}, 48000, b);
  assert(e == Status::unsupported);
  trace("SMF1", e, sizeof src, 0, 0, "events");
  src[9] = 0;
  memset(src + 22, 128, 4);
  e = midi({src, sizeof src}, 48000, b);
  assert(e == Status::malformed);
  trace("Overlong delta", e, sizeof src, 0, 0, "events");
  a.count = 256;
  a.endTick = 256;
  for (U i = 0; i < a.count; i++)
    a.entries[i] = {i, 0, {144, 60, 1}, 0};
  assert(writeMidi(a, dst, sizeof dst, n) == Status::ready &&
         midi({dst, n}, 48000, b) == Status::ready && b.count == 256);
  trace("Full event table", Status::ready, n, n, b.count, "events");
  memcpy(dst + n - 4, dst + 22, 4);
  memcpy(dst + n, "\0\xff\x2f\0", 4);
  dst[21] += 4;
  e = midi({dst, n + 4}, 48000, b);
  assert(e == Status::limit && !b.count && !b.rate);
  trace("One event over", e, n + 4, 0, 0, "events");
}
int main() {
  fprintf(stderr, "sizeof Reader %zu Selection %zu Score %zu Asset %zu\n",
          sizeof reader, sizeof sel, sizeof(Score), sizeof(Asset));
  puts("case,status,input,output,count,unit,reads");
  banks();
  waves();
  songs();
}
