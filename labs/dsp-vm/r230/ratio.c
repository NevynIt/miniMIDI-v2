#include "pcm.h"
uint32_t ratio230(uint32_t src, uint32_t dst, uint32_t pitch) {
  if (!src || !dst)
    return 0;
  uint64_t n = (uint64_t)src * pitch;
  if (n < (uint64_t)dst * 16384 || n > (uint64_t)dst * 262144)
    return 0;
  return (uint32_t)((n + dst / 2) / dst);
}
