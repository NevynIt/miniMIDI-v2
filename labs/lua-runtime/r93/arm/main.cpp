// Freestanding CPU exercise. No drivers, storage or physical output.
#include "record.hpp"
#include "rehearsal.hpp"
#include "surface.hpp"
#include <new>
using namespace routing;
extern "C" {
extern char end;
unsigned results[40];
char *cursor = &end;
void *_sbrk(int n) {
  if (uintptr_t(cursor) + n > 0x2003e000) return reinterpret_cast<void *>(-1);
  auto p = cursor;
  cursor += n;
  return p;
}
void *__dso_handle = nullptr;
void _init() {}
void _fini() {}
}
alignas(mm::Library) static unsigned char files[sizeof(mm::Library)];
alignas(mm::Station) static unsigned char core[sizeof(mm::Station)];
alignas(Rack) static unsigned char instance[sizeof(Rack)];
extern "C" __attribute__((noinline)) void point(unsigned tag) {
  asm volatile("" : : "r"(tag) : "memory");
}
extern "C" void exercise() {
  results[0] = 1;
  new (&recording::song) mini::Sequencer;
  auto fs = new (files) mm::Library(8192);
  auto &s = *new (core) mm::Station(*fs);
  auto &mem = s.synth.memory;
  mem.capacity = 90 * 1024;
  results[1] = sizeof(s);
  results[2] = sizeof(Rack);
  results[3] = sizeof(Bank);
  results[4] = sizeof(Recorder);
  results[5] = sizeof(patchbay::Engine);
  results[6] = sizeof(unison::Bridge);
  auto *r = new (instance) Rack(s);
  auto take = learn(*r);
  Bank bank;
  results[0] = 2;
  for (unsigned i : {0, 1}) {
    auto code = exportLua(take.pad[i]);
    if (compile(s, code, bank.pad[i])) return;
    results[7 + i] = code.size();
  }
  results[9] = mem.peak;
  results[10] = mem.lua + mem.stack + mem.contexts;
  results[11] = cursor - &end;
  if (results[10] || s.openMask) return;
  // Link and exercise the real console module before releasing this rack.
  if (!s.exec(0, "print(mm.patch.read())")) return;
  for (unsigned i = 0; s.busy() && i < 32; i++)
    s.step(i);
  if (s.take(0) != "read\t4\tTDM\ttrue\tfalse\ttrue\n" || s.openMask) return;
  results[26] = mem.peak;
  mem.peak = 0;
  r->~Rack();
  results[0] = 3;
  // Exercise the same R86 job lease alongside a private script loader.
  atlas::Surface surface(s);
  if (!surface.configure(atlas::Policy::Live)) return;
  auto before = mem.lua;
  if (compile(s, exportLua(take.pad[0]), bank.pad[0]) || mem.lua != before) return;
  results[12] = mem.peak;
  results[13] = mem.stack;
  if (!surface.configure(atlas::Policy::Native) || s.openMask) return;
  results[0] = 4;
  for (unsigned n = 0; n < 3; n++) {
    r = new (instance) Rack(s);
    Replay replay;
    const auto &scenario = scenarios[n == 2 ? 5 : 3];
    for (unsigned i = first; i < limit; ++i) {
      Tick row{i};
      bool marked = (n == 0 && (i == 2196 || i == 2197)) || (n != 0 && i == 2201);
      unsigned tag = n ? 2 * n + 2 : i == 2196 ? 0 : 2;
      if (marked) point(tag);
      if (!replay.tick(*r, bank, n ? 1 : 0, scenario, row)) return;
      if (marked) point(tag + 1);
      if (i == 2210 && row.gates != 2) return;
    }
    results[14 + n] = r->read().revision;
    results[17 + n] = r->read().graph;
    results[20 + n] = r->link().releases;
    if (r->link().gates() || r->link().attacks != 2) return;
    if (n == 2) results[23] = r->stats().rejected;
    r->~Rack();
  }
  results[24] = cursor - &end;
  results[25] = mem.lua + mem.stack + mem.contexts;
  results[0] = 5;
}
