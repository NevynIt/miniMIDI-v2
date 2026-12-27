#include "binding.h"
#ifndef __wasm__
#include <stdio.h>
#endif
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x))                                                                  \
      return __LINE__;                                                         \
  } while (0)
// R06 glasshouse-1, straight run, track 0, selected passage.
static const fw_midi chord[] = {{144, 57, 72}, {144, 60, 72}, {144, 64, 72}};
static const fw_midi top[] = {{192, 42, 0}, {176, 74, 96}, {144, 72, 108}};
static const fw_midi off[] = {{128, 72, 0}};
static const fw_midi release[] = {
    {128, 57, 0}, {128, 60, 0}, {128, 64, 0}, {144, 69, 88}};
static const l01_graph graph = {
    .sources = 2,
    .sinks = 6,
    .choices = 2,
    .output = {{L01_PCM, 1}, {L01_MIDI, 0}},
    .input = {{L01_PCM, 2},
              {L01_PCM, 2},
              {L01_PCM, 3},
              {L01_MIDI, 1},
              {L01_MIDI, 1},
              {L01_MIDI, 2}},
    .choice = {{4, {{0, 0}, {0, 2}, {1, 3}, {1, 5}}},
               {4, {{0, 1}, {0, 2}, {1, 4}, {1, 5}}}}};
static _Alignas(64) mm_cell cells[2];
int rows[21][11];
int replay(void) {
  l01_plan plan;
  CHECK(l01_prepare(&plan, &graph) == L01_OK);
  fw_callable request = l01_request;
  unsigned row = 0;
  for (unsigned mode = 0; mode < 3; mode++) {
    frame_source clock;
    frame_tick tick;
    l01_engine engine;
    mm_arena arena;
    mm_track track;
    CHECK(frame_start(&clock, 7, 264000, 48000));
    CHECK(!l01_start(&engine, &plan, &clock.next));
    CHECK(mm_init(&arena, cells, 2) &&
          mm_bind(&arena, &track, 2, 0, 264000 / 32));
    unsigned total = 0, held[2] = {0};
    while (clock.next.block.first <= 316800) {
      CHECK(frame_next(&clock, &tick));
      unsigned f = tick.block.first;
      if (mode == 0 && f == 288000)
        CHECK(!request(&engine, 1));
      l01_snapshot snap;
      CHECK(!l01_boundary(&engine, &tick, &snap));
      if (mode == 1 && f == 288000)
        CHECK(!request(&engine, 1));
      CHECK(mm_advance(&track, f / 32));
      mm_write writer = {0};
      CHECK(mm_writer(&track, &writer));
      int16_t *pcm = mm_output(&writer, 0);
      for (unsigned i = 0; i < 32; i++)
        pcm[i] = (int16_t)(f / 32 + i);
      mm_publish(&writer);
      fw_block block = {tick.block, 0, 0};
      if (f == 264000) {
        block.events = chord;
        block.count = 3;
      }
      if (f == 288000) {
        block.events = top;
        block.count = 3;
      }
      if (f == 295200) {
        block.events = off;
        block.count = 1;
      }
      if (f == 316800) {
        block.events = release;
        block.count = 4;
      }
      l01_payload ports[] = {{&track, 0}, {0, &block}};
      l01_view views[6] = {0};
      unsigned side = mode == 0 ? f >= 288000 : mode == 1 ? f > 288000 : 0;
      CHECK(snap.active == side && snap.revision == 1 + side);
      for (unsigned i = 0; i < 6; i++) {
        int rc = l01_open(&snap, i, ports, 2, &views[i]);
        CHECK(rc == ((i % 3 == 1 - side) ? L01_DISCONNECTED : L01_OK));
      }
      CHECK(views[side].pcm == pcm && views[2].pcm == pcm);
      views[side].cursor = 31;
      CHECK(views[2].cursor == 0 &&
            views[side].pcm[31] - views[2].pcm[0] == 31);
      CHECK(!mm_writer(&track, &writer));
      l01_view *guest = &views[3 + side];
      CHECK(guest->events == block.events && guest->events == views[5].events &&
            guest->count == block.count);
      while (guest->cursor < guest->count) {
        const fw_midi *m = &guest->events[guest->cursor++];
        if (m->status == 144)
          held[side] |= 1u << (m->a - 57);
        if (m->status == 128)
          held[side] &= ~(1u << (m->a - 57));
        total++;
      }
      CHECK(!views[5].cursor);
      if (block.count || f == 287968 || f == 288032 || f == 288064) {
        CHECK(row < 21);
        int *r = rows[row++];
        r[0] = mode;
        r[1] = f;
        r[2] = snap.revision;
        r[3] = views[1].pcm != 0;
        r[4] = snap.plan->map[snap.active][4] != L01_OPEN;
        r[5] = guest->count;
        r[6] = total;
        r[7] = held[0];
        r[8] = held[1];
        r[9] = views[side].pcm[views[side].cursor];
        r[10] = views[2].pcm[views[2].cursor];
      }
      l01_close(&views[side]);
      CHECK(!mm_writer(&track, &writer));
      for (unsigned i = 0; i < 6; i++)
        if (i != side)
          l01_close(&views[i]);
    }
    CHECK(total == 11);
  }
  return row == 21 ? 0 : 1;
}
#ifndef __wasm__
int main(void) {
  int rc = replay();
  if (rc) {
    fprintf(stderr, "failed at %d\n", rc);
    return 1;
  }
  for (unsigned i = 0; i < 21; i++)
    for (unsigned j = 0; j < 11; j++)
      printf("%d%c", rows[i][j], j == 10 ? '\n' : ',');
}
#endif
#ifdef __wasm__
#include <stddef.h>
// Freestanding fixture support only.
void *memset(void *p, int c, size_t n) {
  unsigned char *b = p;
  while (n--)
    *b++ = (unsigned char)c;
  return p;
}
#endif
