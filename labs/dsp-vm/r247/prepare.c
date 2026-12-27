#include "bank.h"
static const uint32_t pitch[] = {
#include "pitch.inc"
};
bool prepare247(prepared247 *dst, const zone247 *z) {
  if (!dst || !z || z->bank > 16383 || z->program > 127 || z->drum > 1 ||
      z->root > 127 || z->low > z->high || z->high > 127 ||
      z->low + 24 < z->root || z->high > z->root + 24 || !z->soft ||
      z->soft > z->hard || z->hard > 127)
    return false;
  const view230 *v = &z->pcm;
  if (!v->data || !v->frames || v->frames > UINT32_MAX / 6 ||
      (v->width != 2 && v->width != 3) ||
      (v->channels != 1 && v->channels != 2) || v->select > 2 ||
      (v->channels == 1 && v->select == 1) ||
      v->bytes < v->frames * v->channels * v->width)
    return false;
  if (z->end ? (z->begin >= z->end || z->end > v->frames) : z->begin != 0)
    return false;
  for (unsigned i = z->low; i <= z->high; i++) {
    unsigned j = i + 24 - z->root;
    if (!(dst->step[j] = ratio230(z->hz, 48000, pitch[j])))
      return false;
  }
  dst->zone = *z;
  return true;
}
