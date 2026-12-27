/* One independent 8x8 sink. One request, four service turns. */
#include "pixel.h"
#include <assert.h>
int main(void) {
  uint8_t rgb[192] = {0}, wire[192] = {0};
  px_view matrix = {wire, sizeof wire, 24, 8, 8, PX_GRB, 1};
  px_job job = {{rgb, sizeof rgb, 24, 8, 8, PX_RGB, 0}, 1, 0, 0};
  px_sink sink;
  if (px_init(&sink, PX_MATRIX, &matrix, 128) ||
      px_put(&job.source, 0, 1, 0xff0000) || px_submit(&sink, &job))
    return 1;
  for (int i = 1; i <= 4; ++i)
    if (px_service(&sink, 16) != (i == 4 ? PX_DONE : PX_MORE))
      return 2;
  assert(sink.last_id == 1 && wire[46] == 128);
  return 0;
}
