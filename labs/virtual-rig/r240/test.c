#include "action.h"
#include "fixture.h"
#include <assert.h>
#include <stdio.h>
extern const action_spec demo_specs[];
unsigned start(void), send_action(unsigned, unsigned, unsigned, unsigned),
    repeat_action(unsigned), reconnect(unsigned), step(void),
    read_value(unsigned, unsigned);
static void row(unsigned code, unsigned expected) {
  assert(code == expected);
  printf("%u", code);
  for (unsigned c = 0; c < 2; c++)
    for (unsigned i = 0; i < 5; i++) {
      unsigned value = read_value(c, i);
      if (i < 3)
        assert(value == read_value(1 - c, i));
      printf(",%u", value);
    }
  puts("");
}
static unsigned pb(void *s, const fw_block *b) {
  (void)s;
  return b->clock.first / 32;
}
static unsigned call(void *s, unsigned n) {
  (void)s;
  return send_action(n % 2, 1, 20 + n, n);
}
static unsigned rr(void *s, const fw_clock *c) {
  (void)s;
  (void)c;
  return step();
}
int main(void) {
  assert(start());
  row(send_action(0, 1, 127, 0), L03_QUEUED);
  row(repeat_action(0), L03_DUPLICATE);
  row(send_action(1, 1, 50, 0), L03_QUEUED);
  row(step(), L03_APPLIED);
  assert(read_value(1, 1) == 100);
  row(step(), L03_STALE);
  row(repeat_action(1), L03_DUPLICATE);
  row(send_action(1, 1, 120, 1), L03_QUEUED);
  row(step(), L03_UNCHANGED);
  row(send_action(0, 2, 1, 1), L03_QUEUED);
  row(reconnect(0), 2);
  row(repeat_action(0), L03_OFFLINE);
  row(step(), L03_OFFLINE);
  row(step(), L03_IDLE);
  row(send_action(0, 2, 2, 1), L03_QUEUED);
  row(step(), L03_REFUSED);
  row(send_action(0, 2, 1, 1), L03_QUEUED);
  row(step(), L03_APPLIED);
  row(send_action(0, 3, 1, 2), L03_UNKNOWN);
  for (unsigned i = 0; i < 4; i++)
    row(send_action(1, 1, 75, 2), L03_QUEUED);
  row(send_action(1, 1, 80, 2), L03_BUSY);
  row(step(), L03_APPLIED);
  row(repeat_action(1), L03_QUEUED);
  for (unsigned i = 0; i < 4; i++)
    row(step(), L03_STALE);
  assert(start());
  fw_fixture f = {.version = 1, .rate = 48000, .blocks = 4};
  fw_row rows[4];
  fw_entries e = {FW_VERSION, pb, rr, call};
  assert(fw_run(&e, NULL, &f, rows) == FW_OK);
  for (unsigned i = 0; i < 4; i++)
    assert(rows[i].call == L03_QUEUED && rows[i].rr == L03_APPLIED);
  assert(read_value(0, 0) == 4 && read_value(1, 1) == 23);
  _Alignas(64) mm_cell cells[4];
  mm_arena a;
  action_hub h;
  action_spec dup[] = {demo_specs[0], demo_specs[0]};
  assert(mm_init(&a, cells, 4) && !action_init(&h, &a, 9, dup, 2) && !a.used);
  assert(action_init(&h, &a, 9, demo_specs, 2));
  action_peer p;
  action_state state;
  action_result result;
  assert(action_connect(&h, 0, &p, &state));
  action_request req = {p, 1, 0, 1, 127};
  assert(action_submit(&h, req) == L03_QUEUED);
  assert(action_disconnect(&h, p) && !action_read(&h, p, &state));
  assert(action_step(&h, &result) == L03_OFFLINE && result.state.revision == 0);
  assert(action_connect(&h, 0, &p, &state));
  req.peer = p;
  req.peer.epoch = 8;
  assert(action_submit(&h, req) == L03_OFFLINE);
  h.state.revision = UINT32_MAX;
  req.peer = p;
  req.expected = UINT32_MAX;
  assert(action_submit(&h, req) == L03_QUEUED &&
         action_step(&h, &result) == L03_EXHAUSTED);
  h.ticket[0] = UINT32_MAX;
  assert(!action_connect(&h, 0, &p, &state));
  action_spec full[ACTION_CAP];
  for (unsigned i = 0; i < ACTION_CAP; i++) {
    full[i] = demo_specs[0];
    full[i].id = 50 + i;
  }
  assert(mm_init(&a, cells, 4));
  assert(!action_init(&h, &a, 10, full, ACTION_CAP + 1));
  assert(action_init(&h, &a, 10, full, ACTION_CAP));
  assert(action_connect(&h, 0, &p, &state) && state.count == ACTION_CAP);
  req = (action_request){p, UINT32_MAX, 0, 57, 127};
  assert(action_submit(&h, req) == L03_QUEUED);
  assert(action_step(&h, &result) == L03_APPLIED);
  assert(result.request.sequence == UINT32_MAX &&
         result.state.values[7] == 100 && result.state.values[0] == 64);
  req.sequence = 1;
  assert(action_submit(&h, req) == L03_DUPLICATE);
  fprintf(stderr,
          "PASS full registry, last entry, sequence rollover refused\n");
  fprintf(stderr,
          "PASS T05 four blocks, clamping, stale, duplicate, busy retry, "
          "reconnect, old epoch, refusal, wrap. Host hub %zu, result %zu plus "
          "256 staging bytes\n",
          sizeof h, sizeof result);
}
