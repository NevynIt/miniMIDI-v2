#include "demo.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void geometry(void) {
  kl_view v;
  kl_image im = {0};
  for (unsigned w = 25; w <= 88; w++)
    for (unsigned rev = 0; rev < 2; rev++) {
      assert(kl_linear(&v, w, 1, KL_PHYSICAL, 21, rev));
      state = (kl_state){0};
      state.notes[0][45] = (kl_cell){5, 0, 1};
      assert(kl_project(&v, &state, 0, &im));
      for (unsigned i = 0; i < w; i++)
        assert(kl_rgb(im.cells[i]) ==
               (i == (rev ? w - 25 : 24) ? 0x190000u : 0));
    }
  assert(!kl_linear(&v, 129, 1, 0, 0, 0) && !kl_linear(&v, 8, 8, 1, 65, 0));
  assert(kl_linear(&v, 128, 1, 0, 0, 0));
  v.map[45] = KL_GAP;
  assert(kl_project(&v, &state, 0, &im) && !im.cells[45].palette);
  v.map[127] = 128;
  kl_image save = im;
  assert(!kl_project(&v, &state, 0, &im) && !memcmp(&im, &save, sizeof im));
  assert(kl_linear(&v, 8, 8, 1, 36, 0));
  state.notes[1][44] = (kl_cell){5, 41, 127};
  assert(kl_project(&v, &state, 1, &im));
  px_view shortview = views[2];
  shortview.bytes = 1;
  memset(grid, 0xa5, sizeof grid);
  assert(kl_pixels(&im, &shortview) == PX_SHORT);
  for (unsigned i = 0; i < sizeof grid; i++)
    assert(grid[i] == 0xa5);
  assert(kl_pixels(&im, &views[2]) == PX_OK);
  for (unsigned i = 0; i < 208; i++)
    assert(grid[i] == (i % 26 >= 24 ? 0xa5 : i == 47 ? 85 : i == 49 ? 255 : 0));
  memset(grid, 0, sizeof grid);
}
static void pressure(void) {
  start();
  assert(show(0, 60, 0, 0));
  for (unsigned i = 0; i < MC_DEPTH; i++)
    assert(kl_feedback(&adapter, &link, (fw_clock){32 * i, 48000, 32}, &image,
                       0, 0) == MC_OK);
  kl_apc save = adapter;
  fw_clock c = {128, 48000, 32};
  assert(kl_feedback(&adapter, &link, c, &image, 0, 0) == MC_BUSY);
  assert(!memcmp(&adapter, &save, sizeof save));
  fw_clock t;
  assert(mc_usb_tx(&link, session, leds, 8, &t, &count) == MC_OK);
  assert(kl_feedback(&adapter, &link, c, &image, 0, 0) == MC_OK &&
         adapter.next == 40);
  session.generation++;
  mc_reset(&link, session);
  assert(kl_feedback(&adapter, &link, c, &image, 0, 0) == MC_DOWN);
  kl_attach(&adapter, session);
  unsigned total = 0;
  for (unsigned i = 0; i < 7; i++)
    total += refresh();
  assert(total == 55 && !refresh());
  c = (fw_clock){frame, 48000, 32};
  assert(kl_feedback(&adapter, &link, c, &image, 1, 1 << 14) == MC_OK);
  assert(mc_usb_tx(&link, session, leds, 8, &t, &count) == MC_OK && count == 2);
  assert(lamp(1) == 0x19904001 && lamp(0) == 0x19905d02);
}
int main(void) {
  geometry();
  pressure();
  start();
  for (unsigned step = 0; step < 5; step++) {
    assert(show(step == 4 ? 2 : !!step, 60, step >= 2, step == 3));
    for (unsigned i = 0; i < 75; i++)
      assert(keys[i] == (!step && i == 36 ? 255 : 0));
    for (unsigned i = 0; i < 264; i++)
      assert(strip[i] ==
             (step == 3 && i == 109 ? 85
              : step < 4 && i == (step < 2 ? 153u : 108u) + 2 * (step == 3)
                  ? 255
                  : 0));
    for (unsigned i = 0; i < 208; i++)
      assert(grid[i] == (step == 3 && i == 116                ? 85
                         : step < 4 && i == 117 + (step == 3) ? 255
                                                              : 0));
    unsigned n, total = 0, hit = 0;
    while ((n = refresh())) {
      assert(n <= 8 && total + n <= 55);
      for (unsigned j = 0; j < n; j++) {
        if (leds[j].a == 8)
          hit = lamp(j);
        else
          assert(!leds[j].b && leds[j].header == 0x19);
      }
      total += n;
    }
    printf("%u,%06x,%06x,%06x,%u,%08x\n", step, color(0, 12),
           color(1, step < 2 ? 51 : 36), color(2, 36), total, hit);
  }
  fprintf(stderr,
          "PASS geometry, snake, padding, refusal, retry, reconnect, mono. "
          "State/view/image/adapter bytes %zu/%zu/%zu/%zu\n",
          sizeof state, sizeof(kl_view), sizeof image, sizeof adapter);
}
