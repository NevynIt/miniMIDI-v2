// Host-only observation storage. The firmware needs the engine, Bridge and
// Ordered instance. No receiver trace is retained there.
#include "../r75/slot.hpp"
#include "order.hpp"
#ifdef NATIVE
#include <cstdio>
#endif
using namespace unison;

struct Applied {
  uint32_t pc, serial, gen, path, midi, result, gates, waited, skipped;
};
struct Output {
  Response state;
  uint32_t last1, last2, pending1, pending2, count;
  Applied log[32];
};
static_assert(sizeof(Output) == 489 * 4);
static Output out;
static Request request;
static Engine engine;
static void record(const Ordered::Notice &item) {
  if (out.count == 32)
    __builtin_trap();
  const auto &p = item.packet;
  const uint32_t midi =
      uint32_t(p.status) << 16 | uint32_t(p.key) << 8 | p.value;
  out.log[out.count++] = {p.source + 1u, p.serial,    p.generation,
                          p.path,        midi,        item.result,
                          item.gates,    item.waited, item.skipped};
}
static Ordered order(record);
static Bridge link(engine, &order);
static uint32_t issued;

#ifdef __wasm__
#define API(name) __attribute__((export_name(#name)))
#else
#define API(name)
#endif
extern "C" {
API(inputs) Request *inputs() { return &request; }
API(step) Output *step() {
  out = {};
  // PC 1 is the switchable sender. Convey its last issued serial with
  // the route cut, even if a packet is still on the previous link.
  order.seal(0, issued);
  if (!runSlot(engine, link, request, out.state))
    return nullptr;
  if (request.edit == Edit::Detach || request.edit == Edit::Panic)
    issued = 0;
  if (!engine.muted())
    for (unsigned i = 0; i < request.count; ++i) {
      auto &p = request.events[i];
      if (p.pc == 1 && p.op != Input::Arrival && p.serial > issued)
        issued = p.serial;
    }
  out.last1 = order.through(0);
  out.last2 = order.through(1);
  out.pending1 = order.pending(0);
  out.pending2 = order.pending(1);
  return &out;
}
}
#ifdef NATIVE
int main(int argc, char **) {
  const size_t width = argc > 1 ? sizeof(Output) : sizeof(Response);
  while (std::fread(&request, sizeof(request), 1, stdin)) {
    if (!step() || std::fwrite(&out, width, 1, stdout) != 1)
      return 1;
  }
  return std::ferror(stdin) ? 2 : 0;
}
#endif
