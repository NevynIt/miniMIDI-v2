// Freestanding CPU exercise. No SDK, drivers or I/O. Use the same lease and
// control path as the application. Start with the shared Atlas settings image.
#include "record.hpp"
#include "replay.hpp"
using namespace atlas;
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
alignas(mm::Station) static unsigned char state[sizeof(mm::Station)];
alignas(mm::Library) static unsigned char files[sizeof(mm::Library)];
alignas(Surface) static unsigned char control[sizeof(Surface)];
extern "C" __attribute__((noinline)) void point(unsigned n) {
  asm volatile("" : : "r"(n) : "memory");
}
extern "C" void exercise() {
  // There is no C runtime startup in this emulator. Construct the R69
  // sequencer before the first shared Panic can reach it.
  new (&recording::song) mini::Sequencer;
  results[0] = 1;
  auto fs = new (files) mm::Library(8192);
  auto s = new (state) mm::Station(*fs);
  auto &m = s->synth.memory;
  m.capacity = 104 * 1024;
  results[1] = sizeof(*s);
  results[2] = sizeof(Surface);
  results[3] = sizeof(mm::Job);
  results[0] = 2;
  if (!boot(*s)) return;
  results[4] = m.peak;
  results[5] = m.lua + m.stack + m.contexts;
  results[6] = cursor - &end;
  auto surf = new (control) Surface(*s);
  auto &d = *surf;
  results[0] = 3;
  m.peak = 0;
  if (!d.configure(Policy::Dormant)) return;
  results[7] = m.peak;
  results[8] = m.lua + m.contexts + m.stack;
  point(1);
  d.midi(1, 176, 49, 1, 1);
  point(2);
  if (!d.configure(Policy::Live)) return;
  results[9] = m.lua;
  results[10] = m.contexts;
  results[11] = m.stack;
  results[12] = cursor - &end;
  results[0] = 4;
  point(3);
  d.midi(1, 176, 49, 1, 2);
  point(4);
  d.midi(1, 176, 49, 1, 3);
  point(5);
  results[13] = d.calls();
  d.midi(0, 144, 71, 95, 5);
  for (int k : {74, 78, 81, 83, 86})
    d.midi(0, 144, k, 90, 5);
  float out[mm::frames];
  point(10);
  s->synth.render(out);
  point(11);
  for (float x : out)
    results[25] += x != 0;
  point(12);
  s->synth.render(out);
  point(13);
  for (int k : {74, 78, 81, 83, 86})
    d.midi(0, 128, k, 0, 6);
  point(14);
  choose(space, [&](Midi m) { deliver(d, m, 6); });
  point(15);
  if (!d.install(space, Policy::Live, mm::asset("runaway.lua"))) return;
  results[0] = 5;
  point(6);
  d.midi(1, 176, 49, 1, 10);
  point(7);
  results[14] = unsigned(d.pages[space].fault);
  results[15] = d.feedback().keys;
  d.midi(0, 128, 71, 0, 11);
  results[16] = d.feedback().keys;
  results[17] = m.lua;
  point(8);
  d.panic();
  point(9);
  s->synth.render(out);
  for (float x : out)
    results[26] += x != 0;
  results[18] = s->synth.active();
  if (!s->workspace) return;
  unsigned i = 0;
  while (i < m.stack && s->workspace[i] == 0xa5)
    ++i;
  results[19] = m.stack - i;
  results[20] = m.peak;
  if (!d.configure(Policy::Native)) return;
  results[21] = m.lua + m.contexts + m.stack;
  results[22] = cursor - &end;
  results[23] = s->synth.faults;
  results[24] = d.feedback().value[1];
  results[0] = 6;
}
