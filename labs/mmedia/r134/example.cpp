// Compile every TU with -DR134_SMALL -DR12_PAGES=8 -DR14, or -DR12_PAGES=16
// -DR14.
#include "audio.hpp"
#ifdef R134_FATFS
#include "fatfs.hpp"
r134::Fat volume;
r134::Walker walk;
#endif
using namespace r134;
static Reader reader;
Slot slots[2];
Stage stage;

// One storage owner. Feed only an idle slot, never either of Stage's
// pointers. Publish completion to the render thread with release/acquire.
Error prepare(IO io, Slot &idle, const char *path, unsigned preset,
              uint32_t id) {
  return idle.prepare(reader, io, path, preset, id);
}
// Called by the audio owner on a successful completion. If rejected, keep
// the pending selection out of the mix. Recycle stage.retire() when idle.
bool accept(Slot &candidate, uint32_t wanted) {
  return stage.activate(candidate, wanted);
}
void tick(int16_t *left, int16_t *right) { stage.render48(left, right); }
// With player.request() on the audio owner, send a copy of cache.request
// and slot generation to storage. Execute this on the loader, then enqueue
// the completed bytes. Audio owner calls slot.supply(id,q,bytes) on success.
bool refill(IO io, const Selection &s, samples::Request q, uint8_t *dst) {
  return s.read(io, q, dst);
}

#ifdef R134_OFFLINE_LINK
// SDK link check only. No USB driver, device access, UI, MIDI, audio I/O
// or flashing. Keep the read side of FatFs and the full sampler in the link.
static FATFS filesystem;
static FatWindow<> filter;
static Info page[32];
alignas(4) static uint8_t staging[Chunk];
static int16_t left[48], right[48];
extern "C" DSTATUS disk_status(BYTE) { return STA_NOINIT; }
extern "C" DSTATUS disk_initialize(BYTE) { return STA_NOINIT; }
extern "C" DRESULT disk_ioctl(BYTE, BYTE, void *) { return RES_NOTRDY; }
extern "C" DRESULT disk_read(BYTE drive, BYTE *dst, LBA_t pos, UINT n) {
  return filter.read(drive, dst, pos, n,
                     [](BYTE, BYTE *, LBA_t, UINT) { return RES_NOTRDY; });
}
int main() {
  if (f_mount(&filesystem, "", 1) != FR_OK)
    return 1;
  filter.bind(filesystem);
  if (!walk.begin())
    return 2;
  Event e;
  while ((e = walk.step()) != Event::end && e != Event::error) {
    if (e != Event::sf2 && e != Event::dspreset)
      continue;
    unsigned written;
    auto io = volume.io();
    if (reader.page(io, walk.path, 0, 1, page, 32, written) != Error::ok)
      continue;
    auto &slot = slots[0];
    if (prepare(io, slot, walk.path, 0, 1) != Error::ok || !accept(slot, 1))
      continue;
    stage.note(60, 99);
    for (unsigned i = 0; i < 1000; ++i) {
      if (slot.player.request()) {
        auto q = slot.player.cache.request;
        if (refill(io, slot.s, q, staging))
          slot.supply(1, q, staging);
        else
          slot.discard(1, q);
      }
      tick(left, right);
    }
    stage.off(60);
    stage.panic();
    break;
  }
  walk.close();
  volume.close();
  filter.clear();
  f_mount(nullptr, "", 0);
  return 0;
}
#endif
