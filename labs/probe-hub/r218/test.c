#include "cases.h"
#include "diag.h"
#include "examples/dummy.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
static diag_ring r;
static diag_sink sink;
static mc_link l;
static mc_session a = {7, 1}, b = {7, 2};
static uint32_t get(const uint8_t *p) {
  return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 |
         (uint32_t)p[3] << 24;
}
static void boundaries(void) {
  fw_clock c = {UINT64_C(1) << 35, 48000, 32};
  mc_frame cmd = {2, {'?', '\n'}}, m;
  mc_reset(&l, a);
  assert(diag_step(&r, &sink, &l, a) == MC_EMPTY);
  r.cursor.write = r.cursor.read = UINT32_MAX - 3;
  r.irq = UINT32_MAX - 1;
  diag_irq(&r);
  diag_irq(&r);
  for (unsigned i = 0; i < 8; i++)
    assert(diag_log(&r, &c, i, 0, 0) == MC_OK);
  assert(diag_log(&r, &c, 99, 1, 1) == MC_BUSY);
  for (unsigned i = 0; i < 4; i++)
    assert(diag_step(&r, &sink, &l, a) == MC_OK);
  assert(diag_step(&r, &sink, &l, a) == MC_BUSY);
  for (unsigned i = 0; i < 4; i++)
    assert(mc_put_bytes(&l, a, MC_RX, &cmd) == MC_OK);
  assert(mc_put_bytes(&l, a, MC_RX, &cmd) == MC_BUSY);
  assert(diag_step(&r, &sink, &l, a) == MC_BUSY);
  assert(diag_step(&r, &sink, &l, a) == MC_BUSY);
  assert(l.bytes[MC_RX].cursor.read == 1);
  for (unsigned i = 0; i < 4; i++) {
    assert(mc_get_bytes(&l, a, MC_TX, &m) == MC_OK);
    assert(m.size == 13 && m.data[0] == 'T' && get(m.data + 5) == 8 &&
           get(m.data + 9) == i);
  }
  for (unsigned i = 0; i < 4; i++) {
    assert(diag_step(&r, &sink, &l, a) == MC_OK);
    assert(mc_get_bytes(&l, a, MC_TX, &m) == MC_OK);
    assert(m.size == 17 && m.data[0] == 'S' && get(m.data + 1) == 1 &&
           get(m.data + 5) == 1 && get(m.data + 9) == UINT32_MAX &&
           get(m.data + 13) == 1);
  }
  for (unsigned i = 4; i < 8; i++) {
    assert(diag_step(&r, &sink, &l, a) == MC_OK);
    assert(mc_get_bytes(&l, a, MC_TX, &m) == MC_OK && get(m.data + 9) == i);
  }
  for (unsigned i = 0; i < 4; i++)
    assert(mc_put_bytes(&l, a, MC_TX, &cmd) == MC_OK);
  assert(mc_put_bytes(&l, a, MC_RX, &cmd) == MC_OK);
  assert(diag_step(&r, &sink, &l, a) == MC_BUSY);
  mc_reset(&l, (mc_session){0, 0});
  assert(diag_step(&r, &sink, &l, a) == MC_DOWN);
  mc_reset(&l, b);
  assert(diag_step(&r, &sink, &l, a) == MC_DOWN);
  assert(diag_step(&r, &sink, &l, b) == MC_EMPTY);
  assert(mc_get_bytes(&l, b, MC_TX, &m) == MC_EMPTY);
  cmd.size = 1;
  assert(mc_put_bytes(&l, b, MC_RX, &cmd) == MC_OK);
  assert(diag_step(&r, &sink, &l, b) == MC_OK);
  assert(mc_get_bytes(&l, b, MC_TX, &m) == MC_OK && m.size == 1 &&
         m.data[0] == '!');
}
static uint32_t logged(void *state, const fw_block *block) {
  uint32_t v = dummy_pb(state, block);
  diag_log(&r, &block->clock, v, 0, 0);
  return v;
}
static void parity(void) {
  fw_entries e = {FW_VERSION, dummy_pb, dummy_rr, dummy_call};
  for (unsigned i = 0; i < 5; i++) {
    fw_row x[4], y[4];
    dummy_state d = {2}, f = {2};
    e.pb = dummy_pb;
    assert(fw_run(&e, &d, &cases[i], x) == FW_OK);
    e.pb = logged;
    mc_reset(&l, (mc_session){0, 0});
    assert(fw_run(&e, &f, &cases[i], y) == FW_OK);
    for (unsigned j = 0; j < cases[i].blocks; j++)
      assert(x[j].pb == y[j].pb && x[j].call == y[j].call &&
             x[j].rr == y[j].rr);
  }
  assert(r.dropped > 1);
}
#define N 100000
static unsigned done;
static void *producer(void *unused) {
  (void)unused;
  for (unsigned i = 1; i <= N; i++) {
    fw_clock c = {i * 32u, 48000, 32};
    diag_log(&r, &c, i, 0, 0);
  }
  __atomic_store_n(&done, 1, __ATOMIC_RELEASE);
  return NULL;
}
int main(void) {
  boundaries();
  parity();
  r = (diag_ring){0};
  mc_reset(&l, b);
  pthread_t thread;
  assert(!pthread_create(&thread, NULL, producer, NULL));
  unsigned last = 0, n = 0;
  for (;;) {
    unsigned finished = __atomic_load_n(&done, __ATOMIC_ACQUIRE);
    diag_irq(&r);
    mc_result rc = diag_step(&r, &sink, &l, b);
    if (rc == MC_EMPTY) {
      if (finished)
        break;
      continue;
    }
    assert(rc == MC_OK);
    mc_frame msg;
    assert(mc_get_bytes(&l, b, MC_TX, &msg) == MC_OK);
    unsigned i = get(msg.data + 9);
    assert(i > last && i <= N && get(msg.data + 1) == i * 32u);
    last = i;
    n++;
  }
  assert(!pthread_join(thread, NULL) && n + r.dropped == N);
  printf("ring=%zu sink=%zu link=%zu. PASS boundaries, stale, saturation, R204 "
         "parity, 100000 concurrent attempts\n",
         sizeof r, sizeof sink, sizeof l);
}
