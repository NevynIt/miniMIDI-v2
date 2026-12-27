#include "keys.h"
bool fm249(void *ctx, const note249 *n, int32_t *sum) {
  keys249 *k = ctx;
  unsigned s = n->slot;
  if (n->fresh) {
    k->slot[s].phase = 0;
    k->slot[s].level = 0;
    k->slot[s].pole = 0;
  }
  for (unsigned i = 0; i < 32; i++) {
    uint16_t level = k->slot[s].level = p229_env(k->slot[s].level, !n->tail);
    if (!level)
      return false;
    int16_t x = p229_osc(&k->slot[s].phase, k->tables.pitch[n->key],
                         k->tables.wave, k->colour * 128);
    int16_t y = k->slot[s].pole =
        p229_pole(k->slot[s].pole, x, 512 + k->cutoff * 254);
    sum[i] += mm208_mul(y, (int16_t)((level * n->velocity) >> 6));
  }
  return true;
}
#if UINTPTR_MAX == UINT32_MAX
_Static_assert(sizeof(keys249) == 60, "provider size");
#endif
