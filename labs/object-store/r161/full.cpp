#include "boot.hpp"
#include "file.hpp"
#include "imports.hpp"
#include "mm161.hpp"
#include "model.hpp"
#include "volume.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
using namespace mm161;
constexpr Status ok = Status::ok;
static r134::Reader reader;
static r134::Slot slot;
static uint32_t playBank(Imports &in, const char *name, unsigned ordinal,
                         unsigned key) {
  auto io = in.io();
  r134::Stage stage;
  auto s = slot.prepare(reader, io, name, ordinal, 1);
  if (s != r134::Error::ok)
    fprintf(stderr, "%s: %s\n", name, r134::reason(s));
  assert(s == r134::Error::ok && stage.activate(slot, 1));
  assert(reader.audit(io, slot.s) == r134::Error::ok);
  stage.note(key, 103);
  uint32_t crc = ~0u, pages = 0, peak = 0;
  uint8_t buf[r134::Chunk];
  for (unsigned i = 0; i < 4000; ++i) {
    if (i == 3600)
      stage.off(key);
    while (slot.player.request()) {
      auto q = slot.player.cache.request;
      assert(slot.s.read(io, q, buf) && slot.supply(1, q, buf));
      ++pages;
    }
    int16_t l[48], r[48], out[96];
    stage.render48(l, r);
    for (unsigned j = 0; j < 48; ++j) {
      out[2 * j] = l[j];
      out[2 * j + 1] = r[j];
      peak = std::max(
          peak, unsigned(std::max(std::abs(int(l[j])), std::abs(int(r[j])))));
    }
    crc = mm161::update(crc, reinterpret_cast<uint8_t *>(out), sizeof out);
  }
  assert(!slot.player.active() && !slot.player.stats.starved && peak &&
         peak < 32768);
  printf("%s %u key=%u peak=%u pages=%u S16LR=%08x\n", name, ordinal, key, peak,
         pages, ~crc);
  return ~crc;
}
static void imports(Project &p) {
  Imports in(p);
  const auto wood = playBank(in, "Light.sf2", 0, 60);
  assert(wood == playBank(in, "Wood.dspreset", 0, 60));
  const auto dusk = playBank(in, "Light.sf2", 2, 60);
  assert(dusk == playBank(in, "Dusk.dspreset", 0, 60));
  for (unsigned k : {60, 72, 84})
    playBank(in, "Ready/Prepared.dspreset", 0, k);
  auto tide = playBank(in, "Tide.dspreset", 0, 60);
  assert(tide == playBank(in, "Stereo/Prepared.dspreset", 0, 60));
  Stream t;
  assert(t.load(p, "Stereo/Waves/Level01.wav") == ok && t.note(60, 127) == ok);
  uint32_t crc = ~0u;
  bool stereo = false;
  for (unsigned ms = 0; ms < 5600; ++ms) {
    int16_t block[96];
    assert(t.service() == ok);
    t.render(block, 48);
    for (int j = 0; j < 96; j += 2)
      stereo |= block[j] != block[j + 1];
    crc = mm161::update(crc, reinterpret_cast<uint8_t *>(block), sizeof block);
  }
  assert(stereo && !t.active() && !t.underruns && t.readBytes == 1048576);
  printf("Tide direct S16LR=%08x reads=%u bytes=%u\n", ~crc, t.reads,
         t.readBytes);
  p.close();
  r134::Stamp stamp;
  assert(!in.io().stat(&in, "Light.sf2", stamp));
}
static uint32_t play(Project &p, unsigned event = 1) {
  uint8_t key;
  assert(p.read("part.bin", event, &key, 1));
  static Stream stream;
  assert(stream.load(p, "Dusk.wav") == ok);
  assert(stream.note(key, 103) == ok);
  uint32_t crc = ~0u;
  for (unsigned i = 0; i < 4000; ++i) {
    int16_t b[96];
    assert(stream.service() == ok);
    stream.render(b, 48);
    crc = mm161::update(crc, reinterpret_cast<uint8_t *>(b), sizeof b);
  }
  assert(!stream.active() && stream.reads == 38 && !stream.underruns);
  return ~crc;
}
// Test-only writer. Only the R138 map in process memory is mutable. The R138
// provider's physical Tide write fence is unchanged and never used here.
struct TestDisk final : files::Model {
  bool put(uint32_t pos, const uint8_t *data, unsigned n) override {
    if (!writable() || pos >= capacity || n > capacity - pos)
      return false;
    for (unsigned i = 0; i < n; ++i)
      memcpy(map[pos + i].data(), data + 512 * i, 512);
    return true;
  }
};
struct NewFile {
  FIL file{};
  bool create(const char *path) {
    return f_open(&file, path, FA_CREATE_NEW | FA_WRITE) == FR_OK;
  }
  Sink sink() {
    return {&file, 8u << 20,
            [](void *ctx, uint32_t off, const uint8_t *data, unsigned n) {
              auto f = static_cast<FIL *>(ctx);
              UINT sent = 0;
              return f_lseek(f, off) == FR_OK && f_tell(f) == off &&
                     f_write(f, data, n, &sent) == FR_OK && sent == n;
            },
            [](void *ctx) { return f_sync(static_cast<FIL *>(ctx)) == FR_OK; }};
  }
  void close() { assert(f_close(&file) == FR_OK); }
};
static bool save(Sink sink, const Project &p, bool edit = false) {
  Builder b(sink, p.version() + unsigned(edit));
  for (unsigned i = 0; i < p.count(); ++i) {
    auto name = p.at(i)->name;
    if (edit && !strcmp(name, "part.bin")) {
      const uint8_t changed[] = {60, 60, 67, 72};
      if (!b.add(name, changed, sizeof changed))
        return false;
    } else if (!b.copy(p, name))
      return false;
  }
  return b.finish() == p.bytes();
}
static void equal(Source a, Source b) {
  assert(a.size == b.size);
  uint8_t x[512], y[512];
  for (unsigned i = 0; i < a.size; i += 512) {
    unsigned n = std::min(512u, a.size - i);
    assert(a.read(i, x, n) && b.read(i, y, n) && !memcmp(x, y, n));
  }
}
static void checkBoot(files::Store &store, const char *path, const char *want) {
  VolumeFile file{store};
  Project record;
  char name[36];
  assert(file.open(path) && record.open(file.source()) == ok &&
         bootName(record, name));
  assert(!strcmp(name, want) && file.close());
}
static void removed(Stream &stream) {
  int16_t frames[96];
  assert(stream.service() == Status::lost);
  stream.render(frames, 48);
  for (auto x : frames)
    assert(!x);
  assert(!stream.active() && !stream.ready());
}
static void volume(bool sd, Project &night, Project &full) {
  TestDisk disk;
  disk.init(sd);
  files::Store store;
  auto mount = [&](bool save) {
    assert(disk.start());
    disk.writing = save;
    assert(store.mount(disk, save));
  };
  auto unmount = [&]() {
    store.detach();
    disk.stop();
  };
  mount(true);
  NewFile f;
  assert(f.create("NIGHT.MMP") && save(f.sink(), night));
  f.close();
  assert(f.create("BANK.MMP") && save(f.sink(), full));
  f.close();
  assert(!f.create("NIGHT.MMP"));
  unmount();
  mount(false);
  VolumeFile a{store}, b{store};
  Project copy;
  assert(a.open("NIGHT.MMP") && copy.open(a.source()) == ok);
  equal(night.source(), copy.source());
  assert(play(copy) == 0x7ffbbd85 && play(copy, 2) == 0x226b2771);
  assert(b.open("BANK.MMP"));
  Project library;
  assert(library.open(b.source()) == ok);
  equal(full.source(), library.source());
  imports(library);
  auto expired = b.source();
  assert(b.close() && b.open("NIGHT.MMP") && !expired.live() && b.close());
  Stream v;
  assert(v.load(copy, "Dusk.wav") == ok && v.note(60, 103) == ok &&
         v.service() == ok);
  int16_t block[96];
  v.render(block, 48);
  disk.inserted = false;
  unmount();
  removed(v);
  disk.inserted = true;
  mount(false);
  assert(!copy.live());
  VolumeFile fresh{store};
  assert(fresh.open("NIGHT.MMP") && copy.open(fresh.source()) == ok);
  assert(play(copy) == 0x7ffbbd85);
  assert(v.load(copy, "Dusk.wav") == ok && v.note(60, 103) == ok);
  disk.shortRead = true;
  auto status = v.service();
  assert((status == Status::io || status == Status::lost) && !v.active());
  disk.shortRead = false;
  unmount();
  mount(true);
  assert(f.create("BOOT0.MMP") && useAtBoot(f.sink(), 1, "NIGHT.MMP", night));
  f.close();
  assert(f.create("EDIT.MMP") && save(f.sink(), night, true));
  f.close();
  unmount();
  mount(false);
  checkBoot(store, "BOOT0.MMP", "NIGHT.MMP");
  VolumeFile edit{store};
  assert(edit.open("EDIT.MMP") && copy.open(edit.source()) == ok &&
         copy.version() == 2);
  uint8_t note;
  assert(copy.read("part.bin", 2, &note, 1) && note == 67);
  assert(play(copy) == 0x7ffbbd85);
  File exported;
  auto name = sd ? "SD.mmp" : "USB.mmp";
  assert(exported.open(name, true) && save(exported.sink(), copy) &&
         exported.close());
  assert(exported.open(name));
  equal(edit.source(), exported.source());
  assert(edit.close());
  unmount();
  mount(true);
  assert(copy.open(exported.source()) == ok);
  assert(f.create("BOOT1.MMP") && useAtBoot(f.sink(), 2, "EDIT.MMP", copy));
  f.close();
  unmount();
  mount(false);
  VolumeFile pref0{store}, pref1{store};
  assert(pref0.open("BOOT0.MMP") && pref1.open("BOOT1.MMP"));
  int picked = -1;
  Project startup;
  char boot[36];
  assert(recover(startup, pref0.source(), pref1.source(), picked) == ok &&
         picked == 1);
  assert(bootName(startup, boot) && !strcmp(boot, "EDIT.MMP"));
  VolumeFile selected{store};
  assert(selected.open(boot) && copy.open(selected.source()) == ok);
  equal(copy.source(), exported.source());
  assert(play(copy) == 0x7ffbbd85 && play(copy, 2) == 0x2a9451b6);
  assert(selected.close() && pref0.close() && pref1.close());
  VolumeFile old{store};
  uint8_t prev[512];
  assert(old.open("OLD.WAV") && store.at(old.file, 0, prev, 512));
  for (auto x : prev)
    assert(x == 42);
  assert(old.close());
  unmount();
  printf("%s: short read, detach, remount, Save As, independent boot, reload, "
         "export passed, sector calls read=%u write=%u\n",
         sd ? "FAT32" : "FAT16", disk.reads, disk.writes);
}
int main() {
  File small, bank;
  Project night, full;
  assert(small.open("Night.mmp") && bank.open("Full.mmp"));
  assert(night.open(small.source()) == ok && full.open(bank.source()) == ok);
  printf("host B Project=%zu Stream=%zu Builder=%zu R134 Reader=%zu Slot=%zu "
         "Stage=%zu\n",
         sizeof(Project), sizeof(Stream), sizeof(Builder), sizeof(reader),
         sizeof(slot), sizeof(r134::Stage));
  imports(full);
  assert(full.open(bank.source()) == ok);
  Stream s;
  assert(s.load(night, "Dusk.wav") == ok && s.note(60, 103) == ok &&
         s.service() == ok);
  assert(small.close() && small.open("Night.mmp"));
  removed(s);
  assert(night.open(small.source()) == ok && play(night) == 0x7ffbbd85);
  for (bool sd : {false, true})
    volume(sd, night, full);
  File usb, sd;
  assert(usb.open("USB.mmp") && sd.open("SD.mmp"));
  equal(usb.source(), sd.source());
  assert(night.open(usb.source()) == ok && night.version() == 2 &&
         play(night) == 0x7ffbbd85 && play(night, 2) == 0x2a9451b6);
  puts("Event 3 before Save As key=65 S16LR=226b2771, after boot and export key=67 S16LR=2a9451b6");
  puts("File -> FAT16 / FAT32 -> file: identical edited project and digital "
       "render.");
}
