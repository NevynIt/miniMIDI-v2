#include "panel.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
static hc_batch batch;
static panel_output out;
static panel_state a, b;
static hc_port one, two;
static fw_clock at(uint64_t f) {
  return (fw_clock){f & ~UINT64_C(31), 48000, 32};
}
static void input(hc_port *port, panel_state *state, uint64_t t, unsigned kind,
                  unsigned id, int x, unsigned page) {
  fw_clock c = at(t);
  hc_report r = {.session = port->session,
                 .offset = t % 32,
                 .kind = kind,
                 .id = id,
                 .x = x};
  assert(hc_input(port, &c, r, 0, &batch) == HC_OK);
  assert(panel_rr(state, &batch, t, page, 6, &out) == PANEL_OK);
  assert(out.device == port->device && out.session == port->session);
}
static void tick(panel_state *p, uint64_t t) {
  batch.count = 0;
  assert(!panel_rr(p, &batch, t, 0, 0, &out));
}
static void failed(panel_result expected, uint64_t t) {
  unsigned char before[sizeof a];
  memcpy(before, &a, sizeof a);
  assert(panel_rr(&a, &batch, t, 1, 1, &out) == expected && !out.count);
  assert(!memcmp(before, &a, sizeof a));
}
int main(void) {
  assert(panel_open(&a, 1, 1, 16, 5) == PANEL_INVALID);
  assert(panel_open(&a, 1, 1, 0, 0) == PANEL_INVALID);
  assert(!hc_attach(&one, 1, 1, 48000) && !hc_attach(&two, 2, 1, 48000));
  assert(!panel_open(&a, 1, 1, 15, 4800) && !panel_open(&b, 2, 1, 15, 4800));
  // R186 masks, R210 sample cadence. Bounce and boot-held must not create
  // actions.
  const unsigned masks[] = {0, 1, 0, 128, 0, 16, 0, 16, 0, 128, 0, 2, 0, 4, 0};
  hc_bank bank = {0}, other = {0};
  unsigned taps = 0;
  const unsigned ids[] = {0, 7, 4, 4, 7, 1, 2};
  for (unsigned i = 0; i < 30; i++) {
    uint64_t t = i * 480;
    fw_clock c = at(t);
    assert(!hc_buttons(&one, &bank, &c, 1, t % 32, masks[i / 2], &batch));
    assert(!panel_rr(&a, &batch, t, 0, 0, &out));
    if (out.count) {
      assert(taps < 7 && out.count == 1 && out.actions[0].kind == PANEL_TAP &&
             out.actions[0].id == ids[taps++]);
    }
  }
  assert(taps == 7);
  const unsigned bounce[] = {1, 0, 1, 0, 0, 0, 0};
  for (unsigned i = 0; i < 7; i++) {
    unsigned t = i * 200;
    fw_clock c = at(t);
    assert(!hc_buttons(&two, &other, &c, 1, t % 32, bounce[i], &batch));
    assert(!panel_rr(&b, &batch, t, 2, 0, &out) && !out.count);
  }
  uint64_t t = UINT64_C(4294967296) - 32;
  input(&one, &a, t, HC_BUTTON, 15, 1, 1);
  input(&one, &a, t, HC_BUTTON, 5, 1, 1);
  input(&one, &a, t, HC_BUTTON, 2, 1, 1);
  input(&two, &b, t, HC_BUTTON, 5, 1, 9);
  input(&one, &a, t + 2, HC_BUTTON, 15, 0, 2);
  input(&two, &b, t + 4799, HC_BUTTON, 5, 0, 3);
  assert(out.count == 1 && out.actions[0].kind == PANEL_TAP &&
         !out.actions[0].shift && out.actions[0].page == 9);
  input(&one, &a, t + 4800, HC_BUTTON, 5, 0, 2);
  assert(out.count == 3 && out.actions[0].id == 5 && out.actions[1].id == 2 &&
         out.actions[2].id == 5);
  for (unsigned i = 0; i < 3; i++) {
    panel_action v = out.actions[i];
    assert(v.kind == (i < 2 ? PANEL_HOLD : PANEL_END) && v.frame == t + 4800 &&
           v.page == 1 && v.focus == 6 && v.shift);
  }
  tick(&a, t + 5000);
  assert(!out.count);
  input(&one, &a, t + 5001, HC_DEVICE, 0, 0, 2);
  assert(out.count == 2 && out.actions[0].kind == PANEL_CANCEL &&
         out.actions[0].shift && out.actions[1].kind == PANEL_LOST);
  failed(PANEL_STALE, t + 5001);
  assert(!panel_open(&a, 1, 2, 15, 32) && !hc_attach(&one, 1, 2, 48000));
  failed(PANEL_STALE, t + 5001);
  t += 6000;
  input(&one, &a, t, HC_ENCODER, 1, INT_MIN, 2);
  assert(out.count == 1 && out.actions[0].delta == INT_MIN);
  batch.count = HC_MAX + 1;
  failed(PANEL_INVALID, t);
  batch.count = 1;
  failed(PANEL_TIME, t - 1);
  batch.events[0].device = 2;
  failed(PANEL_STALE, t);
  batch.events[0].device = 1;
  batch.events[0].kind = HC_BUTTON;
  batch.events[0].unit = HC_BOOL;
  batch.events[0].action = HC_DOWN;
  batch.events[1] = batch.events[0];
  batch.count = 2;
  failed(PANEL_EDGE, t);
  // Fifteen due timers and 25 deltas in one ordered consumer batch.
  for (unsigned i = 0; i < 16; i++)
    input(&one, &a, t, HC_BUTTON, i, 1, 0);
  input(&one, &a, t, HC_ENCODER, 0, 1, 3);
  batch.events[0].frame = t + 100;
  for (unsigned i = 1; i < HC_MAX; i++)
    batch.events[i] = batch.events[0];
  batch.count = HC_MAX;
  assert(!panel_rr(&a, &batch, t + 100, 3, 7, &out) && out.count == PANEL_MAX);
  for (unsigned i = 0; i < PANEL_MAX; i++) {
    assert(out.actions[i].kind == (i < 15 ? PANEL_HOLD : PANEL_TURN));
    assert(out.actions[i].frame == t + (i < 15 ? 32 : 100));
  }
  // Fill all R210 gate/contact slots before retirement.
  for (unsigned i = 0; i < 4; i++) {
    input(&one, &a, t + 100, HC_GATE, i, 1, 0);
    fw_clock c = at(t + 100);
    hc_report r = {.session = 2,
                   .offset = (t + 100) % 32,
                   .kind = HC_CONTACT,
                   .id = i,
                   .touching = 1};
    assert(!hc_input(&one, &c, r, 0, &batch) &&
           !panel_rr(&a, &batch, t + 100, 0, 0, &out));
  }
  input(&one, &a, t + 101, HC_DEVICE, 0, 0, 0);
  assert(batch.count == 25 && out.count == 16 &&
         out.actions[15].kind == PANEL_LOST && !a.down);
  for (unsigned i = 0; i < 15; i++)
    assert(out.actions[i].kind == PANEL_CANCEL);
  input(&two, &b, t + 102, HC_BUTTON, 0, 1, 4);
  input(&two, &b, t + 10000, HC_DEVICE, 0, 0, 4);
  assert(out.count == 2 && out.actions[0].kind == PANEL_CANCEL);
  printf(
      "R186 seven taps, bounce, ties, rollover, two panels, stale input, loss, "
      "25 inputs / 40 actions passed. state/action/output %zu/%zu/%zu bytes\n",
      sizeof a, sizeof(panel_action), sizeof out);
}
