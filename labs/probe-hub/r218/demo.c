#include "cases.h"
#include "diag.h"
#include "examples/dummy.h"
static diag_ring ring;
static diag_sink sink;
static mc_link link;
static mc_session session;
static uint32_t first, step_no;
static dummy_state dummy = {2};
static uint32_t row[14];
/* Actions 0 drain, 1 stall host, 2 detach, 3 attach, 4 query. */
uint32_t step(uint32_t action) {
  if (action == 2)
    mc_reset(&link, (mc_session){0, 0});
  if (action == 3) {
    session.id = 1;
    ++session.generation;
    mc_reset(&link, session);
  }
  if (action == 4) {
    mc_frame cmd;
    cmd.size = 2;
    cmd.data[0] = '?';
    cmd.data[1] = 10;
    row[13] = mc_put_bytes(&link, session, MC_RX, &cmd);
  } else
    row[13] = MC_EMPTY;
  fw_midi events[FW_EVENT_CAP];
  uint32_t n = 0;
  for (unsigned i = 0; i < cases[0].count; i++)
    if (cases[0].input[i].frame / FW_FRAMES == step_no % 3)
      events[n++] = cases[0].input[i].bytes;
  fw_block b = {{first, 48000, FW_FRAMES}, events, n};
  uint32_t word = dummy_pb(&dummy, &b);
  diag_irq(&ring);
  row[0] = first;
  row[1] = word;
  row[2] = diag_log(&ring, &b.clock, word, step_no % 7 == 3, step_no % 5 == 2);
  row[3] = diag_step(&ring, &sink, &link, session);
  mc_frame m;
  row[4] = 0;
  row[5] = 0;
  if (action == 0 && mc_get_bytes(&link, session, MC_TX, &m) == MC_OK) {
    row[4] = m.data[0];
    unsigned offset = m.data[0] == 'S' ? 13 : 1;
    if (m.size >= offset + 4)
      for (unsigned j = 0; j < 4; j++)
        row[5] |= (uint32_t)m.data[offset + j] << (8 * j);
  }
  row[6] = ring.cursor.write - ring.cursor.read;
  row[7] = link.bytes[MC_TX].cursor.write - link.bytes[MC_TX].cursor.read;
  row[8] = ring.overrun;
  row[9] = ring.underrun;
  row[10] = ring.irq;
  row[11] = ring.dropped;
  row[12] = link.session.generation;
  first += 32;
  step_no++;
  return word;
}
uint32_t field(uint32_t i) { return i < 14 ? row[i] : 0; }
#ifdef NATIVE
#include <stdio.h>
int main(void) {
  unsigned a;
  while (scanf("%u", &a) == 1) {
    step(a);
    printf("%u", a);
    for (unsigned i = 0; i < 14; i++)
      printf(",%u", field(i));
    puts("");
  }
}
#endif
