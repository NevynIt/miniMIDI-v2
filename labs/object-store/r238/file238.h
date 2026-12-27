#ifndef FILE238_H
#define FILE238_H
#include "storage238.h"
#include <limits.h>
#include <stdio.h>
/* Worker thread only. Caller opens one binary FILE and holds it until drained.
 */
static inline uint32_t st_stdio(void *ctx, st_op op, uint32_t offset,
                                unsigned char *p, uint32_t n) {
  FILE *f = (FILE *)ctx;
  if (!f)
    return 0;
  if (op == ST_FLUSH)
    return fflush(f) == 0 ? 1 : 0;
#if LONG_MAX < UINT32_MAX
  if (offset > LONG_MAX)
    return 0;
#endif
  if (fseek(f, (long)offset, SEEK_SET))
    return 0;
  return (uint32_t)((op == ST_WRITE || op == ST_STREAM_OUT)
                        ? fwrite(p, 1, n, f)
                        : fread(p, 1, n, f));
}
#endif
