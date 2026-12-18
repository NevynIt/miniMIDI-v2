// Run the actual Arm archive in a freestanding process, with no board I/O.
#include "station.hpp"
#include <cstdint>
#include <new>
extern "C" {
extern char end;
unsigned results[20];
void *_sbrk(int n) {
  static char *p = &end;
  if (uintptr_t(p) + n > 0x2003e000) return reinterpret_cast<void *>(-1);
  auto r = p;
  p += n;
  return r;
}
}
using namespace mm;
alignas(Station) static unsigned char storage[sizeof(Station)];
alignas(Library) static unsigned char folders[sizeof(Library)];
extern "C" void exercise() {
  auto lib = new (folders) Library(8192);
  auto s = new (storage) Station(*lib);
  auto &m = s->synth.memory;
#if ARM_TIDE
  m.capacity = 64 * 1024;
  s->limits.slice = 96;
  s->limits.perState = 36 * 1024;
  s->synth.notify = [](int, int status, int, int) {
    ++results[status == 144 ? 1 : status == 128 ? 2 : status == 176 ? 3 : 4];
  };
  s->line(0, "run /flash/show.lua");
  while (s->busy())
    s->step(s->now + 1);
  results[5] = s->lastPeak;
  results[6] = m.capacity - m.free();
  View src;
  if (!lib->read("/flash/show.lua", src)) return;
  std::string cmd = "eval ";
  for (char c : src)
    cmd += c == '\n' ? ' ' : c;
  s->synth.notify = nullptr;
  s->line(0, cmd);
  while (s->busy())
    s->step(s->now + 1);
  results[7] = s->lastPeak;
  results[8] = m.capacity - m.free();
  results[9] = s->errors;
  results[10] = s->openMask;
  results[0] = 4;
#else
  m.capacity = 104 * 1024;
  s->limits.slice = 128;
  results[0] = 1;
  for (unsigned i = 0; i < 3; i++) {
    s->line(i, "lua");
    results[1 + i] = m.lua;
  }
  results[4] = m.stack;
  for (unsigned i = 0; i < 3; i++) {
    s->line(i, "local t={} for k=1,200 do t[k]=k end; x=42");
  }
  while (s->busy())
    s->step(0);
  s->line(1, "while true do end");
  s->step(1);
  s->line(2, "assert(x==42)");
  for (int i = 0; i < 25; i++)
    s->step(2);
  results[5] = (s->running(1) && !s->running(2));
  for (unsigned i = 0; i < 3; i++)
    s->stop(i);
  results[6] = m.lua + m.stack + m.contexts;
  results[0] = 2;
  s->line(0, "run /flash/orbit.lua");
  while (s->busy())
    s->step(3);
  results[7] = s->lastPeak;
  results[8] = s->synth.live.count;
  results[9] = m.lua + m.stack + m.contexts;
  results[10] = s->errors;
  results[0] = 3;
  s->line(0, "lua");
  View src;
  if (!lib->read("/flash/orbit.lua", src)) return;
  s->exec(0, src, Mode::Shell);
  while (s->busy())
    s->step(4);
  if (!s->workspace) return;
  unsigned i = 0;
  while (i < m.stack && s->workspace[i] == 0xa5)
    i++;
  results[11] = m.stack - i;
  s->line(0, "exit");
  results[12] = s->synth.reserveDelay(m.capacity / 2);
  s->line(1, "lua");
  results[13] = s->errors;
  results[14] = m.audio;
  results[15] = m.lua + m.stack + m.contexts;
  s->synth.reserveDelay(0);
  results[16] = sizeof(Station);
  results[17] = sizeof(Job);
  s->line(1, "lua");
  s->line(1, "exit");
  results[18] = m.lua + m.stack + m.contexts;
  results[19] = sizeof(Tone);
  s->line(0, "eval local fmt=mm.lua.compile('be:Qf'); local "
             "a=fmt:unpack((fmt:pack({'18446744073709551615',0.25}))); "
             "assert(a[1]=='18446744073709551615' and a[2]==.25)");
  while (s->busy())
    s->step(10);
  if (s->errors == 1 && !s->openMask && m.free() == m.capacity) results[0] = 4;
#endif
}
