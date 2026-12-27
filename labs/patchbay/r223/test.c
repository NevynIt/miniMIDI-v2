#include "binding.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
  l01_graph g = {.sources = 16, .sinks = 16, .choices = 4};
  for (unsigned i = 0; i < 16; ++i) {
    g.output[i] = (l01_port){L01_MIDI, 0};
    g.input[i] = (l01_port){L01_MIDI, 1};
    for (unsigned j = 0; j < 4; j++) {
      g.choice[j].count = 16;
      g.choice[j].edge[i] = (l01_edge){j, i};
    }
  }
  l01_plan p = {0};
  assert(!l01_prepare(&p, &g));
  l01_plan old = p;
  g.choice[3].edge[15].sink = 16;
  assert(l01_prepare(&p, &g) == L01_INVALID);
  g.choice[3].edge[15].sink = 14;
  g.choice[3].edge[15].source = 4;
  assert(l01_prepare(&p, &g) == L01_FANIN);
  g.choice[3].edge[15].sink = 15;
  g.output[4].rank = 1;
  assert(l01_prepare(&p, &g) == L01_ORDER);
  g.output[4].rank = 2;
  assert(l01_prepare(&p, &g) == L01_ORDER);
  g.output[4].kind = L01_PCM;
  assert(l01_prepare(&p, &g) == L01_TYPE);
  g.choices = 5;
  assert(l01_prepare(&p, &g) == L01_INVALID);
  assert(!memcmp(&old, &p, sizeof p));
  frame_source clock;
  assert(frame_start(&clock, 9, 0, 48000));
  l01_engine e;
  assert(!l01_start(&e, &p, &clock.next));
  l01_snapshot snap = {0};
  assert(!l01_request(&e, 0));
  assert(!l01_request(&e, 3));
  assert(l01_request(&e, 4) == L01_INVALID);
  assert(l01_request(&e, 1) == L01_BUSY);
  frame_tick wrong = clock.next;
  wrong.epoch++;
  assert(l01_boundary(&e, &wrong, &snap) == L01_CLOCK);
  wrong = clock.next;
  wrong.block.first += 32;
  assert(l01_boundary(&e, &wrong, &snap) == L01_CLOCK);
  assert(!snap.revision && !l01_boundary(&e, &clock.next, &snap));
  assert(snap.active == 3 && snap.revision == 2);
  assert(l01_boundary(&e, &clock.next, &snap) == L01_CLOCK);
  fw_midi events[16] = {{0}};
  fw_block b = {snap.tick.block, events, 17};
  l01_payload ports[16] = {0};
  ports[3].midi = &b;
  l01_view views[16] = {0};
  assert(l01_open(&snap, 0, ports, 16, views) == L01_INVALID);
  b.count = 16;
  b.clock.first = 32;
  assert(l01_open(&snap, 0, ports, 16, views) == L01_CLOCK);
  b.clock.first = 0;
  for (unsigned i = 0; i < 16; i++) {
    assert(!l01_open(&snap, i, ports, 16, &views[i]));
    assert(views[i].events == events && views[i].count == 16 &&
           !views[i].cursor);
    views[i].cursor = i;
    assert(l01_open(&snap, i, ports, 16, &views[i]) == L01_BUSY);
  }
  for (unsigned i = 0; i < 16; i++) {
    assert(views[i].cursor == i);
    l01_close(&views[i]);
  }
  g.choices = 1;
  g.choice[0].count = 2;
  g.choice[0].edge[1] = (l01_edge){1, 0};
  g.output[0].kind = g.output[1].kind = g.input[0].kind = L01_PCM;
  assert(l01_prepare(&p, &g) == L01_FANIN);
  g.choice[0].count = 1;
  assert(!l01_prepare(&p, &g) && !l01_start(&e, &p, &clock.next));
  assert(!l01_boundary(&e, &clock.next, &snap));
  _Alignas(64) mm_cell cell;
  mm_arena arena;
  mm_track track;
  mm_write w = {0};
  assert(mm_init(&arena, &cell, 1) && mm_bind(&arena, &track, 1, 0, 1));
  ports[0].pcm = &track;
  assert(mm_writer(&track, &w));
  assert(l01_open(&snap, 0, ports, 16, views) == L01_BUSY);
  mm_publish(&w);
  assert(l01_open(&snap, 0, ports, 16, views) == L01_CLOCK);
  assert(mm_writer(&track, &w));
  mm_publish(&w);
  printf(
      "PASS full plan, 16 readers x 16 events, bad alternative, type/order, "
      "audio/MIDI fan-in, queue, stale timing, lease refusal and recovery\n");
  printf("host bytes plan %zu engine %zu snapshot %zu view %zu graph %zu\n",
         sizeof p, sizeof e, sizeof snap, sizeof views[0], sizeof g);
}
