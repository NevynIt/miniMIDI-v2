#include "mapper.h"
#ifdef __wasm__
#include <stddef.h>
void *memset(void *d, int c, size_t n) {
  uint8_t *p = d;
  while (n--)
    *p++ = c;
  return d;
}
void *memcpy(void *d, const void *s, size_t n) {
  uint8_t *p = d;
  const uint8_t *q = s;
  while (n--)
    *p++ = *q++;
  return d;
}
#endif
static _Alignas(64) mm_cell cells[1];
static mm_arena arena;
static bank224 bank;
static hc_port port;
static xy_mapper map;
static xy_output output;
static hc_batch batch;
static uint32_t frame;
static xy_config cfg = {
    {{2048, 0, 64, 127, 2, 74, 0}, {2048, 0, 64, 127, 2, 1, 1}},
    0,
    60,
    100,
    0,
    0,
    0};
int start(unsigned hold) {
  if (hold > 1 || map.online)
    return 0;
  cfg.hold = hold;
  return mm_init(&arena, cells, 1) &&
         init224(&bank, &arena, xy_slots, 3, 239) == OK224 &&
         hc_attach(&port, 7, port.session + 1, 48000) == HC_OK &&
         xy_bind(&map, &cfg, &port);
}
int send(unsigned kind, unsigned id, int x, int y, unsigned touching) {
  fw_clock c = {frame, 48000, 32};
  frame += 32;
  hc_report r = {port.session, 0, kind, id, x, y, touching};
  return hc_input(&port, &c, r, 0, &batch) == HC_OK &&
         xy_apply(&map, &bank, &batch, 1, &output) == OK224;
}
unsigned readout(unsigned i) {
  if (i < 3) {
    write224 w;
    get224(&bank, i, &w);
    return w.value;
  }
  if (i == 3)
    return bank.revision;
  if (i == 4)
    return batch.count;
  if (i == 5)
    return output.count;
  if (i >= 6 && i < 6 + output.count) {
    fw_midi m = output.midi[i - 6];
    return m.status << 16 | m.a << 8 | m.b;
  }
  if (i == 9)
    return frame - 32;
  if (i == 10)
    return port.session;
  return 0;
}
