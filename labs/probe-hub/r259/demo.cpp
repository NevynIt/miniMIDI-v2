#include "hat.hpp"
using namespace lcd259;
static Controller c;
static Renderer lcd;
static uint8_t ram[Bytes];
static hc_port port;
static hc_bank bank;
static hc_batch batch;
static fw_clock clock259{0, 48000, 32};
alignas(64) static mm_cell cells[AQ_DEPTH];
static action_hub hub;
static unsigned epoch;
static bool mode(uint32_t, uint32_t v, uint32_t *out) {
  *out = v;
  return v <= 4;
}
static bool pattern(uint32_t, uint32_t v, uint32_t *out) {
  *out = v;
  return true;
}
static bool trigger(uint32_t old, uint32_t v, uint32_t *out) {
  if (v >= 128)
    return false;
  *out = v | ((old ^ 0x80000000u) & 0x80000000u);
  return true;
}
static const action_spec specs[] = {
    {Mode, 0, mode}, {Pattern, 0x11111111, pattern}, {Trigger, 0, trigger}};
extern "C" {
unsigned sample(unsigned mask) {
  if (mask > 255)
    return L03_ERROR;
  for (unsigned i = 0; i < 2; i++) {
    if (hc_buttons(&port, &bank, &clock259, epoch, 0, mask, &batch) != HC_OK)
      return L03_ERROR;
    clock259.first += 480;
    if (batch.count)
      return c.input(batch, hub);
  }
  return L03_IDLE;
}
unsigned start() {
  mm_arena arena;
  action_state s;
  action_peer p;
  port = {};
  bank = {};
  clock259.first = 0;
  if (!mm_init(&arena, cells, AQ_DEPTH) ||
      !action_init(&hub, &arena, ++epoch, specs, 3) ||
      !action_connect(&hub, 0, &p, &s) || !c.start(p, s, 1, epoch) ||
      hc_attach(&port, 1, epoch, 48000) != HC_OK ||
      lcd.init(ram, Bytes) != PX_OK)
    return 0;
  c.ui.state.routes[0] = 1;
  c.ui.state.enabled = 1;
  return sample(0) == L03_IDLE;
}
unsigned apply_one() {
  action_result r{};
  auto rc = action_step(&hub, &r);
  if (rc != L03_IDLE && rc != L03_ERROR && !c.feedback(r))
    return L03_ERROR;
  return rc;
}
void advance() {
  if (c.ui.state.running)
    c.head(c.ui.state.step + 1);
}
uint8_t *paint() {
  if (lcd.begin(c.ui) != PX_OK)
    return nullptr;
  for (unsigned i = 0; i < 240; i++)
    if (lcd.tick() != (i == 239 ? PX_DONE : PX_MORE))
      return nullptr;
  return ram;
}
unsigned field(unsigned k) {
  switch (k) {
  case 0:
    return c.ui.view;
  case 1:
    return c.ui.cursor;
  case 2:
    return c.ui.state.hits;
  case 3:
    return c.revision;
  case 4:
    return c.status;
  case 5:
    return c.pending;
  case 6:
    return c.ui.held;
  case 7:
    return c.ui.state.running;
  case 8:
    return c.ui.state.panic;
  case 9:
    return c.ui.channel;
  case 10:
    return c.ui.note;
  case 11:
    return c.ui.state.sound;
  default:
    return 0;
  }
}
}
#ifdef NATIVE
#include <stdio.h>
int main() {
  if (!start())
    return 1;
  unsigned a;
  while (scanf("%u", &a) == 1) {
    unsigned rc = 0;
    if (a == 256)
      rc = apply_one();
    else if (a == 257)
      advance();
    else
      rc = sample(a);
    auto p = paint();
    if (!p)
      return 2;
    printf("%u,%u", a, rc);
    for (unsigned i = 0; i < 12; i++)
      printf(",%u", field(i));
    puts("");
    fwrite(p, 1, Bytes, stderr);
  }
}
#endif
