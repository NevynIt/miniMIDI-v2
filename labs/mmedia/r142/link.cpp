// Disconnected SDK size comparison, built in three configurations. No startup
// write or output device. A board operator owns the medium and the commands.
#include "audio.hpp"
#include "card.hpp"
using namespace r142;
static files::Store disk;
static files::Sampler stream;
static r134::Slot slot;
static r134::Reader reader;
static r134::Stage stage;
static int16_t l[48], r[48];
static uint8_t page[2048];
static unsigned volatile command;
static files::Device *volatile provider;
#if R142_PREPARE
static Card card;
#endif
int main() {
  auto *device = provider;
  unsigned cmd = command;
  if (!cmd || !device || !device->start())
    return 0;
  if (cmd == 1) {
    if (!disk.mount(*device) || !stream.bind(disk))
      return 1;
    auto io = stream.io();
    if (slot.prepare(reader, io, tide::patch, 0, 1) != r134::Error::ok ||
        !stage.activate(slot, 1))
      return 1;
    stage.note(60, 99);
    for (unsigned i = 0; i < 1000; i++) {
      if (slot.player.request()) {
        auto q = slot.player.cache.request;
        if (!slot.s.read(io, q, page) || !slot.supply(1, q, page))
          return 1;
      }
      stage.render48(l, r);
    }
    stage.panic();
    stream.close();
  }
#if !FF_FS_READONLY
  // Link the normal R138 writer even in the control build.
  static files::File file;
  if (cmd == 2) {
    unsigned n;
    if (!disk.mount(*device, true) || !disk.newFolder() ||
        !disk.create(file, tide::patch) ||
        !disk.write(file, reinterpret_cast<const uint8_t *>(tide::preset),
                    tide::small, n) ||
        !disk.sync(file) || !disk.close(file))
      return 1;
  }
#endif
#if R142_PREPARE
  if (cmd == 3)
    return !(disk.mount(*device) && card.source(disk) &&
             card.verify(disk, command >> 16));
  if (cmd == 4)
    return !(disk.mount(*device, true) && card.prepare(disk, command >> 16));
#endif
  disk.detach();
  return 0;
}
