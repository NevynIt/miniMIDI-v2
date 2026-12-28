#include "D01/final/contract.hpp"
#include "memory.h"
using namespace minimidi;
using Ring = Track<Pcm, 8, 3>;
// One history tap, one ordered overwrite and a later tap. No advance inside
// job.
#if MODE == 0
struct Owner {
  Pcm *base;
  Block now;
};
#elif MODE == 1
using Owner = Ring;
#else
using Owner = mm_track;
#endif
extern "C" int job(Owner *t, int delta, int16_t replacement) {
#if MODE == 2
#ifdef LEAN
  mm_read a;
  a.track = nullptr;
  mm_write w;
  w.track = nullptr;
#else
  mm_read a{};
  mm_write w{};
#endif
  if (!mm_reader(t, &a))
    return -1;
  auto before = mm_input(&a, delta)[31];
  mm_release(&a);
  if (!mm_writer(t, &w))
    return -1;
  mm_output(&w, delta)[31] = replacement;
  mm_publish(&w);
  if (!mm_reader(t, &a))
    return -1;
  auto after = mm_input(&a, delta)[31];
  mm_release(&a);
#else
#if MODE == 0
  auto p = &t->base[(t->now + delta) & 7];
#else
  auto p = t->edit(delta);
  if (!p)
    return -1;
#endif
  auto before = p->sample[31];
  p->sample[31] = replacement;
  auto after = p->sample[31];
#endif
  return before - after;
}
extern "C" unsigned meta() { return sizeof(Owner); }
