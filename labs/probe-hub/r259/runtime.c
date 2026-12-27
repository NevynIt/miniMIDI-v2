// R240 freestanding WASM helpers
#include <stddef.h>
#ifdef __wasm__
void *memset(void *d, int v, size_t n) {
  while (n)
    ((unsigned char *)d)[--n] = v;
  return d;
}
void *memcpy(void *d, const void *s, size_t n) {
  while (n) {
    --n;
    ((unsigned char *)d)[n] = ((const unsigned char *)s)[n];
  }
  return d;
}
#endif
