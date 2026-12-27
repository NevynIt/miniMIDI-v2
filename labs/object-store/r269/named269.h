#ifndef MM_NAMED269_H
#define MM_NAMED269_H
#include "file238.h"
#include "stream269.h"
/* Fixture only. Open a trusted local name off the scheduling lane. */
static inline FILE *p24_named(st_store *h, const char *path) {
  FILE *f = fopen(path, "rb");
  if (!f)
    return NULL;
  long n;
  if (fseek(f, 0, SEEK_END) || (n = ftell(f)) <= 0 ||
      (uint64_t)n > UINT32_MAX ||
      !st_mount(h, ST_FILE, NULL, (uint32_t)n, false)) {
    fclose(f);
    return NULL;
  }
  return f;
}
#endif
