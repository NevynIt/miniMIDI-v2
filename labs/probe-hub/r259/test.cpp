#include "demo.cpp"
#include <cassert>
#include <cstdio>
#include <cstring>
int main() {
  assert(start());
  assert(lcd.init(ram, Bytes - 1) == PX_SHORT);
  assert(lcd.init(ram, Bytes) == PX_OK);
  assert(lcd.begin(c.ui) == PX_OK);
  assert(lcd.tick() == PX_MORE);
  auto initial = c.ui;
  assert(sample(Down) == L03_IDLE);
  assert(lcd.begin(c.ui) == PX_INVALID);
  for (int i = 1; i < 240; i++)
    assert(lcd.tick() == (i == 239 ? PX_DONE : PX_MORE));
  assert(lcd.tick() == PX_IDLE);
  static uint8_t saved[Bytes];
  memcpy(saved, ram, Bytes);
  c.ui = initial;
  assert(paint() && !memcmp(saved, ram, Bytes));
  c.ui.channel = 16;
  assert(!paint());
  assert(start());
  assert(sample(K1) == L03_QUEUED);
  action_result result;
  assert(action_step(&hub, &result) == L03_APPLIED);
  auto fake = result;
  fake.request.value++;
  assert(!c.feedback(fake) && c.pending);
  fake = result;
  fake.request.peer.ticket++;
  assert(!c.feedback(fake) && c.pending);
  assert(c.feedback(result) && !c.feedback(result));
  assert(sample(0) == L03_IDLE);
  action_peer other;
  action_state state;
  assert(action_connect(&hub, 1, &other, &state));
  assert(action_submit(&hub, {other, 1, state.revision, Mode, 2}) ==
         L03_QUEUED);
  assert(sample(K2) == L03_QUEUED);
  assert(action_step(&hub, &result) == L03_APPLIED);
  assert(!c.feedback(result));
  assert(apply_one() == L03_STALE && c.ui.state.running && !c.ui.state.sound);
  assert(start());
  assert(action_connect(&hub, 1, &other, &state));
  for (unsigned i = 1; i <= AQ_DEPTH; i++)
    assert(action_submit(&hub, {other, i, state.revision, Mode, 1}) ==
           L03_QUEUED);
  assert(sample(K2) == L03_BUSY && !c.pending);
  assert(start());
  assert(sample(Up) == L03_IDLE && c.ui.view == Overview);
  assert(sample(0) == L03_IDLE && sample(Center) == L03_IDLE && c.ui.held);
  hc_report lost{};
  lost.kind = HC_DEVICE;
  lost.session = epoch;
  assert(hc_input(&port, &clock259, lost, nullptr, &batch) == HC_OK);
  assert(c.input(batch, hub) == L03_OFFLINE && !c.ui.held && !c.pending);
  assert(start());
  batch = {};
  batch.count = 1;
  batch.events[0].device = 1;
  batch.events[0].session = epoch - 1;
  assert(c.input(batch, hub) == L03_OFFLINE);
  assert(sample(Up | Down | Left | Right) == L03_IDLE && c.ui.view == Play &&
         c.ui.note == 60);
  assert(start());
  c.sequence = UINT32_MAX;
  assert(sample(K2) == L03_EXHAUSTED);
  printf("PASS snapshot, geometry, wrong peer/value, duplicate, stale "
         "revision, queue full, disconnect, opposing directions, exhaustion. "
         "Host controller %zu renderer %zu\n",
         sizeof c, sizeof lcd);
}
