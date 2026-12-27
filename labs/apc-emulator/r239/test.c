#include "demo.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
  assert(start(0));
  unsigned k, i, t;
  int x, y;
  while (scanf("%u,%u,%d,%d,%u", &k, &i, &x, &y, &t) == 5) {
    assert(send(k, i, x, y, t));
    for (unsigned j = 0; j < 9; j++)
      printf(j < 6 ? "%u," : j == 8 ? "%06x\n" : "%06x,", readout(j));
  }
  assert(!map.online && output.device == 7 && output.session == 1 &&
         output.frame == 416);
  hc_batch stale = batch;
  assert(start(1));
  assert(xy_apply(&map, &bank, &stale, 2, &output) == STALE224);
  assert(send(HC_CONTACT, 0, 0, 0, 1) && send(HC_CONTACT, 0, 0, 0, 0));
  assert(!output.count && readout(0) == 0 && readout(1) == 127);
  for (i = 0; i < 16; i++)
    assert(send(HC_BUTTON, i, 1, 0, 0));
  for (i = 0; i < 4; i++) {
    assert(send(HC_GATE, i, 1, 0, 0));
    assert(send(HC_CONTACT, i, 0, 0, 1));
  }
  assert(send(HC_DEVICE, 0, 0, 0, 0) && batch.count == 25 &&
         output.count == 3 && readout(8) == 0x803c00);
  assert(start(0));
  xy_config custom = cfg;
  custom.axis[0] = (xy_axis){0, 12, 64, 88, 3, 10, 1};
  custom.channel = 15;
  assert(xy_bind(&map, &custom, &port));
  custom.axis[0].dead = 32767;
  assert(!xy_bind(&map, &custom, &port));
  assert(send(HC_REL, 0, INT32_MAX, 0, 0) && readout(6) == 0xbf0a0c);
  assert(send(HC_AXIS, 0, 0, 0, 0) && readout(0) == 88);
  xy_output before = output;
  assert(xy_apply(&map, &bank, &batch, 1, &output) == ORDER224);
  batch.count = 26;
  assert(xy_apply(&map, &bank, &batch, 2, &output) == INVALID224);
  batch.count = 2;
  batch.events[0].value = 65535;
  batch.events[1] = batch.events[0];
  batch.events[1].unit = HC_BOOL;
  assert(xy_apply(&map, &bank, &batch, 2, &output) == INVALID224);
  assert(!memcmp(&before, &output, sizeof output) && readout(0) == 88);
  int prior = 128;
  for (i = 0; i < 65536; i++) {
    assert(send(HC_AXIS, 0, i, 0, 0));
    int n = readout(0);
    assert(n <= prior && n >= 12 && output.count <= 1);
    prior = n;
  }
  assert(prior == 12);
  fprintf(stderr,
          "PASS 25 to 3, hold, stale, invalid, order, 65536 inverted inputs, "
          "mapper/output %zu/%zu bytes\n",
          sizeof map, sizeof output);
}
