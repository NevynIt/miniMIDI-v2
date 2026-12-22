// The only "disk" here is a synthetic regular file, opened read-only.
#include "audio.hpp"
#include "fatfs.hpp"
#include <cassert>
#include <cstdio>
#include <diskio.h>
#include <string>
using namespace r134;
static FILE *disk;
static unsigned transactions, sectors, multi, scattered, maxSector, last;
extern "C" DSTATUS disk_initialize(BYTE) { return 0; }
extern "C" DSTATUS disk_status(BYTE) { return 0; }
extern "C" DRESULT disk_ioctl(BYTE, BYTE, void *) { return RES_PARERR; }
static DRESULT raw(BYTE drive, BYTE *dst, LBA_t sector, UINT count) {
  assert(!drive && count && count <= 4);
  ++transactions;
  sectors += count;
  multi += count == 4;
  scattered += last && (sector > last + 100000 || last > sector + 100000);
  last = sector + count;
  maxSector = std::max(maxSector, unsigned(last));
  return !fseek(disk, long(sector) * 512, SEEK_SET) &&
                 fread(dst, 512, count, disk) == count
             ? RES_OK
             : RES_ERROR;
}
static FatWindow<> filter;
extern "C" DRESULT disk_read(BYTE drive, BYTE *dst, LBA_t sector, UINT n) {
  return filter.read(drive, dst, sector, n, raw);
}
static FATFS volume;
static Fat media;
static Walker walker;
static Reader reader;
static Slot slot;
static uint8_t bytes[Chunk];

static unsigned play(const char *path, unsigned ordinal) {
  auto io = media.io();
  transactions = sectors = multi = scattered = 0;
  assert(slot.prepare(reader, io, path, ordinal, 4) == Error::ok);
  assert(slot.s.zones == 1);
  auto &p = slot.player;
  auto &z = p.index.zones[0];
  assert(z.frames == 77175 &&
         p.cache.starts[0].limit == (R12_PAGES - Rolling) * 1024);
  unsigned setup = transactions;
  transactions = sectors = multi = scattered = 0;
  unsigned reads = 0, total = 0;
  int16_t l[64], r[64];
  uint32_t crc = ~0u;
  p.note(60, 105);
  for (unsigned i = 0; i < 3312; ++i) {
    if (i == 2800)
      p.off(60);
    while (p.request()) {
      auto q = p.cache.request;
      assert(slot.s.read(io, q, bytes) && slot.supply(4, q, bytes));
      total += q.size;
      ++reads;
    }
    p.render(l, r);
    crc = samples::update(crc, reinterpret_cast<uint8_t *>(l), 128);
    crc = samples::update(crc, reinterpret_cast<uint8_t *>(r), 128);
  }
  printf("FAT %s setup %u disk calls, stream %u/%u bytes, disk %u calls %u "
         "sectors %u aligned 2 KiB %u long jumps, CRC %08x\n",
         ordinal ? "SF2" : "DS", setup, reads, total, transactions, sectors,
         multi, scattered, ~crc);
  assert(!p.stats.starved && ~crc == 0xc423726b &&
         total == z.frames * 2 - (R12_PAGES - Rolling) * Chunk &&
         scattered >= 4 && multi >= 55);
  media.close();
  ++media.epoch;
  filter.clear();
  assert(slot.s.verify(io) == Error::changed &&
         !slot.s.read(io, {z.file, z.offset, 1}, bytes));
  return setup;
}
// Also time the actual disk_read calls emitted by FatFs. Model a 2 ms
// command plus 8 ms/sector, or charge every command 34 ms regardless of
// length. Both models reproduce the observed 34 ms full-page transfer.
// Hold the results off the audio core until the simulated deadline.
static unsigned paced(const char *path, unsigned ordinal, bool flat,
                      unsigned stall) {
  auto io = media.io();
  assert(slot.prepare(reader, io, path, ordinal, 4) == Error::ok);
  Stage stage;
  assert(stage.activate(slot, 4));
  auto &p = slot.player;
  stage.note(60, 99);
  transactions = sectors = multi = scattered = 0;
  unsigned due = 0, count = 0, total = 0, maxRead = 0, after = 0;
  bool busy = false;
  uint32_t crc = ~0u;
  for (unsigned ms = 0; ms < 4000; ++ms) {
    if (ms == 3600)
      stage.off(60);
    if (busy && ms >= due) {
      assert(slot.supply(4, p.cache.request, bytes));
      busy = false;
    }
    if (!busy && p.request()) {
      auto q = p.cache.request;
      auto t = transactions, n = sectors;
      assert(slot.s.read(io, q, bytes));
      ++count;
      total += q.size;
      unsigned delay = flat ? 34 * (transactions - t)
                            : 2 * (transactions - t) + 8 * (sectors - n);
      if (count == 32 && stall)
        delay = stall;
      maxRead = std::max(maxRead, delay);
      due = ms + delay;
      busy = true;
    }
    int16_t l[48], r[48];
    stage.render48(l, r);
    crc = samples::update(crc, reinterpret_cast<uint8_t *>(l), 96);
    crc = samples::update(crc, reinterpret_cast<uint8_t *>(r), 96);
    if (ms >= 2500 && l[0])
      ++after;
  }
  printf("FAT %s %s stall %u peak %u ms, %u transfers/%u bytes, %u commands, "
         "%u starved blocks, %u missing, CRC %08x\n",
         ordinal ? "SF2" : "DS", flat ? "fixed" : "scaled", stall, maxRead,
         count, total, transactions, p.stats.starved, p.stats.missing, ~crc);
  assert(after && !p.active() && !p.stats.clipped);
  assert(!p.stats.missing && ~crc == 0xfdca130c);
  return p.stats.missing;
}

int main() {
  setbuf(stdout, nullptr);
  disk = fopen("lab.img", "rb");
  assert(disk && f_mount(&volume, "", 1) == FR_OK);
  assert(volume.fs_type == FS_FAT16);
  assert(walker.begin());
  unsigned sf = 0, ds = 0, steps = 0, first = 0;
  bool shown = false;
  unsigned firstCalls = 0;
  std::string dusk, rr;
  for (;;) {
    assert(++steps < 1000);
    auto ev = walker.step();
    assert(ev != Event::error && ev != Event::skipped);
    if (ev == Event::end)
      break;
    if (ev == Event::sf2) {
      ++sf;
      if (!first) {
        first = steps;
        firstCalls = transactions;
        Info preview;
        assert(reader.describe(media.io(), walker.path, 0, 1, preview) ==
               Error::ok);
        assert(!strcmp(preview.title, "Reed"));
        shown = true;
      }
    }
    if (ev == Event::dspreset) {
      ++ds;
      if (suffix(walker.path, "dusk.dspreset"))
        dusk = walker.path;
      else
        rr = walker.path;
    }
  }
  assert(sf == 8 && ds == 2 && dusk.size() > 800 && walker.complete &&
         !walker.skipped);
  printf("FAT16 2000000000 bytes, first match step %u of %u, %u entries %u SF2 "
         "%u loose, longest preset path %zu bytes, %u disk calls %u sectors\n",
         first, steps, walker.seen, sf, ds, dusk.size(), transactions, sectors);
  printf(
      "first path after mount %u disk commands, resumed after reading preset\n",
      firstCalls);
  assert(shown && first == 1 && walker.begin("Copies"));
  for (int i = 0; i < 6; ++i)
    assert(walker.step(false) == Event::folder);
  assert(walker.step(false) == Event::end);
  assert(!walker.begin("../Copies"));
  Info rows[32];
  unsigned n;
  assert(reader.page(media.io(), "Archive.SF2", 352, 8, rows, 32, n) ==
         Error::ok);
  assert(n == 32 && rows[31].count == 384 && rows[31].program == 127 &&
         rows[31].bank == 9 && !strcmp(rows[31].title, "Lantern"));
  assert(reader.transferred <= 6 * Chunk);
  printf("page 352-383 generation 8 metadata %u reads %u bytes\n", reader.reads,
         reader.transferred);
  assert(reader.load(media.io(), rr.c_str(), 0, 9, slot.s) == Error::ok &&
         slot.s.zones == 3);
  auto cold = play("Archive.SF2", 382);
  filter.bind(volume);
  auto warm = play("Archive.SF2", 382);
  assert(cold > 50000 && warm < 110);
  filter.bind(volume);
  play(dusk.c_str(), 0);
  filter.bind(volume);
  for (auto p : {"Archive.SF2", dusk.c_str()}) {
    unsigned which = suffix(p, ".sf2") ? 382 : 0;
    paced(p, which, false, 0);
    paced(p, which, true, 0);
    paced(p, which, false, 130);
  }
  media.close();
  filter.clear();
  assert(maxSector > 3800000);
  f_mount(nullptr, "", 0);
  fclose(disk);
}
