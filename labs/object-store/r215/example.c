#include "delayed.h"
#include "fixture.h"
#include <assert.h>
#include <stdio.h>
typedef struct {
  aq_queue q;
  aq_token token;
  aq_delay double_worker;
} example;
static uint32_t observe(void *state, const fw_block *block) {
  example *e = state;
  aq_range r;
  assert(block->clock.frames == 32);
  if (!block->clock.first)
    return aq_submit(&e->q, (aq_request){1, 2, 100, 64}, 0, &e->token);
  aq_status s = aq_poll(&e->q, e->token, &r);
  if (s == AQ_READY) {
    assert(r.length == 64 && r.offset == 100 && r.data[0] == 101 &&
           r.data[63] == 164);
  } else
    assert(!r.data && !r.length);
  return s;
}
static uint32_t consume(void *state, uint32_t result) {
  example *e = state;
  return result == AQ_READY ? aq_retire(&e->q, e->token) : AQ_BUSY;
}
static uint32_t turn(void *state, const fw_clock *clock) {
  example *e = state;
  (void)clock;
  return aq_step(&e->double_worker, &e->q);
}
int main(void) {
  _Alignas(64) static mm_cell cells[4];
  static example e;
  mm_arena arena;
  assert(mm_init(&arena, cells, 4) && aq_init(&e.q, &arena));
  fw_entries api = {FW_VERSION, observe, turn, consume};
  fw_fixture fixture = {
      .version = FW_FIXTURE_VERSION, .rate = 48000, .blocks = 4};
  fw_row rows[4];
  assert(fw_run(&api, &e, &fixture, rows) == FW_OK);
  assert(rows[0].pb == AQ_ACCEPTED && rows[0].rr == TAKE);
  assert(rows[1].pb == AQ_BUSY && rows[1].rr == STAGE);
  assert(rows[2].pb == AQ_BUSY && rows[2].rr == FINISH);
  assert(rows[3].pb == AQ_READY && rows[3].call == AQ_ACCEPTED &&
         rows[3].rr == IDLE);
  puts("PASS T05 v1 frames 0 submit, 32 staged after poll, 64 published after "
       "poll, 96 observed and retired");
}
