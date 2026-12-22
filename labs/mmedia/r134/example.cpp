// Minimum loading side. Compile every TU with -DR12_PAGES=16 -DR14.
// Feed only an idle slot. Never copy a primed Player or touch the live cache
// on this thread. Publish completion to the render thread with release/acquire.
#include "adapter.hpp"
#ifdef R134_FATFS
#include "fatfs.hpp"
r134::Fat volume;
r134::Walker walk;
#endif
using namespace r134;
struct Slot {
  Selection s;
  samples::Player player;
};
static Reader reader;
Slot slots[2];
Error prepare(IO io, Slot &idle, const char *path, unsigned preset,
              uint32_t id) {
  Error e = reader.load(io, path, preset, id, idle.s);
  return e == Error::ok ? prime(io, idle.s, idle.player) : e;
}
// Execute on the loader, then enqueue the completed bytes with slot id,
// generation and request. Audio owner calls cache.supply only if still pending.
bool refill(IO io, const Selection &s, samples::Request q, uint8_t *dst) {
  return s.read(io, q, dst);
}
