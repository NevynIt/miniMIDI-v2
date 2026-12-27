#include "mapping.h"
#include <stddef.h>
#ifdef __wasm__
void *memset(void *d, int v, size_t n) {
  while (n)
    ((unsigned char *)d)[--n] = v;
  return d;
}
void *memcpy(void *d, const void *s, size_t n) {
  while (n) {
    --n;
    ((unsigned char *)d)[n] = ((const unsigned char *)s)[n];
  }
  return d;
}
#endif
static _Alignas(64) mm_cell cells[AQ_DEPTH + 1];
static bank224 bank;
static hc_port port;
static mapping260 map;
static action_hub hub;
static action_peer peer, other;
static macro260 macro;
static unsigned frame, last_id, last_value;
static const spec224 spec = {"Tone", 0, 127, 41, CC224, MIDI224};
static binding260 target = {260, 0, 0, 0, CC224, MIDI224, 20, 120};
static bool send_x(uint32_t old, uint32_t v, uint32_t *out) {
  (void)old;
  *out = v > 100 ? 100 : v;
  return true;
}
static bool gate(uint32_t old, uint32_t v, uint32_t *out) {
  (void)old;
  *out = v;
  return v <= 1;
}
int reset(void) {
  mm_arena arena;
  action_state s;
  const action_spec actions[] = {{1, 12, send_x}, {2, 0, gate}};
  frame = last_id = last_value = 0;
  port = (hc_port){0};
  map = (mapping260){0};
  macro = (macro260){0};
  return mm_init(&arena, cells, AQ_DEPTH + 1) && init224(&bank, &arena, &spec, 1, 260) == OK224 &&
         hc_attach(&port, 7, 9, 48000) == HC_OK && action_init(&hub, &arena, 1, actions, 2) &&
         action_connect(&hub, 0, &peer, &s) && action_connect(&hub, 1, &other, &s);
}
int run(int op, int x) {
  frame += 32;
  fw_clock clock = {frame, 48000, 32};
  if (op <= 1) {
    hc_batch batch;
    hc_report report = {.kind = HC_AXIS, .id = 1, .session = 9, .x = x};
    if (hc_axis(&port, &clock, report, 20, 120, &batch) != HC_OK || batch.count != 1) return -1;
    return op ? move260(&map, batch.events, &bank, 1, 260) : learn260(&map, batch.events, &bank, target);
  }
  if (op == 2) return recall260(&map, map.saved, &bank, 9);
  if (op == 3) {
    write224 w = {0, CC224, MIDI224, x};
    return set224(&bank, (stamp224){frame, 1, 118}, &w, 1) == OK224 ? APPLIED260 : INVALID260;
  }
  if (op == 4) {
    item260 steps[] = {{1, 123}, {2, x ? 2 : 1}, {1, 57}, {2, 0}};
    return start260(&macro, &hub, peer, steps, 4) ? 6 : 7;
  }
  if (op == 5) {
    if (macro.index < macro.count) {
      last_id = macro.items[macro.index].id;
      last_value = macro.items[macro.index].value;
    }
    return 10 + submit260(&macro, &hub);
  }
  if (op == 6) {
    action_result r;
    action_status s = action_step(&hub, &r);
    if (s != L03_IDLE && s != L03_ERROR) {
      last_id = r.request.id;
      last_value = r.request.value;
      feedback260(&macro, &r);
    }
    return 10 + s;
  }
  if (op == 7) return 10 + action_submit(&hub, (action_request){other, frame, hub.state.revision, 1, 88});
  return -1;
}
unsigned field(unsigned i) {
  unsigned values[] = {frame,       bank.cell->pcm[0], map.picked,          bank.revision,
                       last_id,     last_value,        hub.state.values[0], hub.state.values[1],
                       macro.index, macro.pending,     hub.state.revision};
  return i < 11 ? values[i] : 0;
}
#ifndef __wasm__
#include <assert.h>
#include <stdio.h>
static void checks(void) {
  assert(reset() && run(0, 20) == LEARNED260 && run(1, 80) == FOLLOW260 && field(1) == 41);
  assert(run(1, 44) == APPLIED260 && field(1) == 44);
  assert(run(4, 0) == 6);
  for (unsigned j = 0; j < AQ_DEPTH; j++)
    assert(run(7, 0) == 11);
  assert(run(5, 0) == 19 && !field(9) && !macro.sequence);
  assert(run(6, 0) == 12 && run(5, 0) == 11);
  assert(reset());
  item260 same = {1, 12};
  assert(start260(&macro, &hub, peer, &same, 1) && run(5, 0) == 11 && run(6, 0) == 13 && field(8) == 1 &&
         !field(10));

  assert(reset());
  assert(!run(1, 20) && run(0, 20) == LEARNED260);
  assert(run(1, -5) == WAIT260 && run(1, 47) == FOLLOW260 && field(1) == 41);
  assert(run(1, 44) == APPLIED260 && field(1) == 44);
  assert(run(1, 999) == APPLIED260 && field(1) == 120);
  assert(run(3, 60) == APPLIED260 && run(1, 80) == WAIT260 && run(1, 55) == FOLLOW260 && field(1) == 60);
  assert(run(2, 0) == LEARNED260 && !field(2));
  binding260 bad = map.saved;
  bad.unit = PAN224;
  assert(!recall260(&map, bad, &bank, 9));
  bad = map.saved;
  bad.hi = 128;
  assert(!recall260(&map, bad, &bank, 9));
  bad = map.saved;
  bad.schema++;
  assert(!recall260(&map, bad, &bank, 9));
  hc_event e = {.frame = frame,
                .device = 7,
                .session = 8,
                .kind = HC_AXIS,
                .id = 1,
                .action = HC_VALUE,
                .unit = HC_U16};
  assert(!move260(&map, &e, &bank, 1, 260));
  e.session = 9;
  e.frame = 1;
  assert(move260(&map, &e, &bank, 1, 260) == ORDER260);
  item260 i = {1, 1};
  assert(!start260(&macro, &hub, peer, &i, 5));
  assert(run(4, 0) == 6 && run(5, 0) == 11 && run(5, 0) == 19 && run(4, 0) == 7);
  assert(run(6, 0) == 12 && field(6) == 100 && field(8) == 1);
  assert(run(7, 0) == 11 && run(5, 0) == 11 && run(6, 0) == 12 && field(9));
  assert(run(6, 0) == 14 && !field(9) && run(5, 0) == 10);
  assert(reset() && run(4, 1) == 6 && run(5, 0) == 11 && run(6, 0) == 12 && run(5, 0) == 11 &&
         run(6, 0) == 18 && run(5, 0) == 10 && field(6) == 100);
  assert(reset() && run(4, 0) == 6);
  for (int j = 0; j < 4; j++)
    assert(run(5, 0) == 11 && run(6, 0) == 12);
  assert(field(6) == 57 && !field(7) && field(8) == 4 && run(5, 0) == 10);
  assert(start260(&macro, &hub, peer, &i, 1) && run(5, 0) == 11 && action_disconnect(&hub, peer) &&
         run(6, 0) == 16 && field(6) == 57);
  fprintf(stderr,
          "PASS pickup, peer, recall, units, range, schema, stale session/order, capacity, busy, stale "
          "revision, refusal, ordered feedback, disconnect. Host mapping %zu macro %zu bytes\n",
          sizeof map, sizeof macro);
}
int main(void) {
  checks();
  int op, x;
  while (scanf("%d%d", &op, &x) == 2) {
    int status = op == 8 ? reset() : run(op, x);
    printf("%d,%d,%d", op, x, status);
    for (int i = 0; i < 11; i++)
      printf(",%u", field(i));
    puts("");
  }
}
#endif
