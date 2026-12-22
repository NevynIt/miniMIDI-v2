// Minimum loading side. Compile every TU with -DR12_PAGES=16 -DR14.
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
