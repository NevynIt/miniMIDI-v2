#include "cv.h"
#include <assert.h>
#include <stdio.h>
extern unsigned replay(void);
extern cv233 fixture;
extern int16_t *render(unsigned, unsigned, unsigned), *history(void);
int main(void) {
  assert(replay() == 32 && fixture.lane[0].pcm[1] == 6144 &&
         fixture.lane[0].pcm[9] == 30720 && !fixture.lane[1].pcm[31]);
  assert(fwrite(fixture.lane, 64, 4, stdout) == 4);
  mc_link l = {0};
  mc_session key = {1, 1};
  mc_reset(&l, key);
  fw_block b = {{0, 48000, 32}, 0, 0};
  mc_packet p[] = {{9, 144, 48, 120}, {15, 248, 0, 0}};
  mc_window w;
  assert(mc_usb_rx(&l, key, b.clock, p, 2) == MC_OK &&
         mc_get_midi(&l, key, MC_RX, &w) == MC_OK);
  uint8_t o[16] = {31, 31};
  cv233 s = {.in = &w, .offset = o, .zero = 60};
  assert(pb233(&s, &b) == 32 && !s.lane[1].pcm[30] &&
         s.lane[0].pcm[31] == -6144);
  w.count = 0;
  for (int k = 1; k <= 2; k++) {
    w.clock.first = b.clock.first = k * 32;
    assert(pb233(&s, &b) == 32);
    for (int i = 0; i < 32; i++) {
      int high = k * 32 + i < 79;
      assert(!!s.lane[2].pcm[i] == high && !!s.lane[3].pcm[i] == high &&
             s.lane[1].pcm[i]);
    }
  }
  w.count = 2;
  o[0] = 1;
  o[1] = 0;
  assert(!pb233(&s, &b));
  o[1] = 3;
  w.event[0].data = (fw_midi){128, 47, 0};
  w.event[1].data = (fw_midi){144, 48, 0};
  assert(pb233(&s, &b) && s.lane[1].pcm[2] && !s.lane[1].pcm[3]);
  w.count = 1;
  o[0] = 0;
  for (int n = 0; n < 128; n++) {
    w.event[0].data = (fw_midi){144, n, 127};
    assert(pb233(&s, &b) && s.pitch == ((n > 120 ? 120 : n) - 60) * 512);
  }
  w.event[0].data = (fw_midi){176, 123, 0};
  assert(pb233(&s, &b) && !s.pitch && !s.gate && !s.clock && !s.trig);
  assert(dac233(-32768, 20, 65000) == 20 && dac233(32767, 20, 65000) == 65000);
  reverse233 r = {.zero = 60};
  w.count = 0;
  hc_event e = {.frame = 64,
                .kind = HC_CV,
                .unit = HC_UV,
                .value = 1000000,
                .calibration = 1};
  e.calibration = 0;
  assert(back233(&r, &e, &w, o) < 0);
  e.calibration = 1;
  e.value = -10000000;
  assert(!back233(&r, &e, &w, o) && r.pitch == 0);
  e.value = 10000000;
  assert(!back233(&r, &e, &w, o) && r.pitch == 127);
  e.value = 1000000;
  assert(!back233(&r, &e, &w, o) && r.pitch == 72);
  e = (hc_event){
      .frame = 65, .kind = HC_GATE, .unit = HC_BOOL, .action = HC_DOWN};
  assert(back233(&r, &e, &w, o) == 1 && w.event[0].data.a == 72 && o[0] == 1);
  r.pitch = 43;
  e.action = HC_UP;
  w.count = 16;
  assert(back233(&r, &e, &w, o) < 0 && r.active);
  w.count = 1;
  assert(back233(&r, &e, &w, o) == 1 && w.event[1].data.a == 72);
  e.id = 1;
  e.action = HC_DOWN;
  assert(back233(&r, &e, &w, o) == 1 && w.event[2].data.status == 248);
  for (int root = 0; root <= 103; root++) {
    int16_t *pcm = render(root, 60, 8000), *h = history();
    assert(pcm);
    for (int j = 0; j < 4; j++) {
      int n = root + (int[]){0, 7, 12, 24}[j];
      assert(h[6 * j * 12000 + 4] == (n > 120 ? 120 : n) &&
             h[6 * (j * 12000 + 8000) + 4] == -1);
    }
    if (root == 0 || root == 60 || root == 103) {
      assert(fwrite(pcm, 2, 48000, stdout) == 48000 &&
             fwrite(h, 12, 48000, stdout) == 48000);
    }
  }
}
