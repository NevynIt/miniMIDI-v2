#include "vm.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
extern const program266 gate;
extern int32_t *render(unsigned, unsigned);
extern int16_t *audio(void);
static const struct {
  unsigned count, level, gate;
  fw_midi m[4];
} cases[] = {
#include "cases.inc"
};
static void reject(unsigned pc, word266 w, error266 expected) {
  program266 p = gate;
  p.code[pc] = w;
  bound266 b;
  assert(check266(&p, &b) == expected);
}
int main(void) {
  bound266 plan;
  assert(!check266(&gate, &plan) && plan.max_steps == 149);
  reject(1, (word266){16, 0, 1, 0}, FLOW266);
  reject(1, (word266){15, 0, 0, 0}, OP266);
  reject(3, (word266){60, 12, 3, 0}, ARG266);
  reject(2, (word266){52, 1, 131, 0}, READ266);
  reject(18, (word266){55, 129, 1, 0}, FULL266);
  program266 p = gate;
  p.size = 33;
  assert(check266(&p, &plan) == SIZE266);
  p = gate;
  p.size = 32;
  p.sample = 24;
  for (int i = 20; i < 32; i++)
    p.code[i] = (word266){4, 11, 10, 0};
  for (int i = 20; i < 23; i++)
    p.code[i] = gate.code[18];
  p.code[23] = gate.code[20];
  p.code[24] = gate.code[21];
  p.code[30] = gate.code[23];
  p.code[31] = gate.code[24];
  for (int i = 1; i < 20; i += 5)
    p.code[i].b = 23;
  assert(!check266(&p, &plan) && plan.max_steps == 280);
  int16_t in[32], out[32];
  for (int j = 0; j < 32; j++)
    in[j] = j == 31 ? 32767 : j * 2048 - 32768;
  vm266 v = {0};
  fw_block b = {{0, 48000, 32}, cases[0].m, 5};
  assert(!run266(&gate, &v, &b, in, out));
  b.count = 4;
  b.events = cases[20].m;
  assert(run266(&p, &v, &b, in, out) && v.steps == 280);
  assert(!check266(&gate, &plan));
  for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; i++) {
    b.events = cases[i].m;
    b.count = cases[i].count;
    int initial = cases[i].gate ? cases[i].level : 0;
    v = (vm266){.gain = initial};
    assert(run266(&gate, &v, &b, in, out) && v.steps == plan.steps[b.count]);
    assert(v.count == b.count &&
           !memcmp(v.out, b.events, b.count * sizeof(fw_midi)));
    int gain = initial;
    if (b.count) {
      gain = (b.events[b.count - 1].b * 32768 + 63) / 127;
      if (gain > 32767)
        gain = 32767;
    }
    assert(v.gain == gain);
    for (unsigned j = 0; j < 32; j++) {
      int n = in[j] * gain + 16384;
      assert(out[j] == n / 32768 - (n % 32768 < 0));
    }
  }
  fw_midi cc = {176, 74, 0};
  b.count = 1;
  b.events = &cc;
  for (unsigned i = 0; i < 128; i++) {
    cc.b = i;
    assert(run266(&gate, &v, &b, in, out));
    assert(v.gain == (i == 127 ? 32767 : (int)(i * 32768 + 63) / 127));
  }
  cc.b = 128;
  out[0] = 42;
  assert(!run266(&gate, &v, &b, in, out) && out[0] == 42 && v.gain == 32767);
  for (unsigned i = 0; i < gate.size; i++) {
    for (unsigned op = 0; op < 256; op++) {
      p = gate;
      p.code[i].op = op;
      if (!check266(&p, &plan))
        assert(plan.max_steps <= 280);
    }
  }
  for (unsigned i = 0; i < 4; i++) {
    int32_t *rows = render(48, i);
    assert((rows && rows[0] == (int[]){0, FLOW266, ARG266, READ266}[i]));
    if (i)
      continue;
    assert(fwrite(rows, 4, 30, stdout) == 30 &&
           fwrite(audio(), 2, 48000, stdout) == 48000);
  }
}
