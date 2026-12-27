#include "audio.h"
#include "binding.h"
#include "manager.h"
#include "mm_comm.h"
#include "panel.h"
#include "pixel.h"
#include "plans.inc"
#include "stream269.h"
#include "synth.h"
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
#else
#include <stdio.h>
#endif
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x))                                                                  \
      return __LINE__;                                                         \
  } while (0)
extern void reset_pulse(void), end_pulse(void);
extern int render_pulse(instance236 *, const fw_block *, int32_t *);
enum { BLOCKS = 96 };
int16_t pcm[BLOCKS][64];
uint32_t rows[BLOCKS][12];
static _Alignas(64) mm_cell pool[12], install[32];
static unsigned char media[BLOCKS * 64], ring[64 * 64];
static const installed255 catalog[] = {{1, plans}, {2, plans + 1}};
static const l01_graph graph = {
    .sources = 2,
    .sinks = 2,
    .choices = 2,
    .output = {{L01_PCM, 1}, {L01_PCM, 1}},
    .input = {{L01_PCM, 2}, {L01_PCM, 2}},
    .choice = {{2, {{0, 0}, {1, 1}}}, {2, {{0, 1}, {1, 0}}}}};
static struct {
  manager255 manager;
  scheduler dispatch;
  frame_tick tick;
  uint64_t time;
  mc_link link;
  hc_port port;
  panel_state panel;
  px_sink strip;
  px_view led;
  uint8_t rgb[3], display[3];
  mm_track tracks[4];
  audio_pair audio;
  p229 synth;
  st_store store;
  p24 stream;
  l01_engine engine;
  l01_plan plan;
  l01_snapshot snap;
  unsigned patch, late, turns;
  int sink;
} g;
static uint64_t now(void *v) {
  (void)v;
  return g.time;
}
static int load(unsigned id) {
  manager255 *m = &g.manager;
  CHECK(!command_255(m, SELECT255, id, NULL));
  if (id == 2) {
    CHECK(command_255(m, LOAD255, 0, NULL) == ORDER255);
    end_pulse();
    CHECK(!command_255(m, STOP255, 0, NULL));
  }
  CHECK(!command_255(m, LOAD255, 0, NULL));
  CHECK(!command_255(m, INIT255, 0, NULL));
  reset_pulse();
  CHECK(!command_255(m, READY255, 0, NULL));
  frame_tick t = g.tick;
  t.epoch = id;
  CHECK(!command_255(m, START255, 0, &t));
  CHECK(m->loaded == id && m->image.plan->context == (id == 1));
  return 0;
}
static uint32_t panel_turn(void *v, const fw_clock *clock) {
  (void)v;
  unsigned i = clock->first / 32;
  hc_batch input = {0};
  panel_output actions;
  if (i + 1 == g.patch) {
    hc_report turn = {.session = 1, .kind = HC_ENCODER, .x = 1};
    CHECK(!hc_input(&g.port, clock, turn, 0, &input));
  }
  CHECK(!panel_rr(&g.panel, &input, clock->first + 31, 0, 0, &actions));
  CHECK(actions.count == (i + 1 == g.patch));
  if (actions.count) {
    CHECK(actions.actions[0].kind == PANEL_TURN);
    fw_callable edit = l01_request;
    CHECK(!edit(&g.engine, actions.actions[0].delta));
    CHECK(edit(&g.engine, 0) == L01_BUSY);
  }
  CHECK(!px_put(&g.led, 0, 0, g.snap.active ? 0xff9944 : 0x55ffcc));
  CHECK(!px_submit(&g.strip, &(px_job){g.led, i + 1, 0, 0}));
  CHECK(px_service(&g.strip, 1) == PX_DONE);
  g.time += 50;
  return 0;
}
static uint32_t prefetch(void *state, const fw_clock *c) {
  (void)c;
  p24_service(state);
  g.time += 80;
  return ++g.turns;
}
static uint32_t render(void *v, const fw_block *b) {
  unsigned i = b->clock.first / 32;
  int32_t pulse[32];
  unsigned char asset[64];
  CHECK(p24_block(&g.stream, b->clock.first, asset));
  for (unsigned j = 0; j < 64; j++)
    CHECK(asset[j] == media[i * 64 + j]);
  g.sink = render_pulse(&g.manager.image, b, pulse);
  CHECK(g.sink == (i >= 2 && i < 64));
  mm_write w = {0};
  CHECK(mm_writer(g.tracks, &w));
  g.synth.output = mm_output(&w, 0);
  CHECK(p229_pb(v, b) == 32);
  g.synth.output = NULL;
  mm_publish(&w);
  CHECK(mm_writer(g.tracks + 1, &w));
  int16_t *layer = mm_output(&w, 0);
  for (unsigned j = 0; j < 32; j++) {
    if (i < 4)
      CHECK(pulse[j] == oracle[i * 32 + j]);
    int16_t sample = (int16_t)(asset[2 * j] | (unsigned)asset[2 * j + 1] << 8);
    layer[j] = mm208_sat(sample + pulse[j] / 2);
  }
  mm_publish(&w);
  l01_payload data[2] = {{g.tracks, NULL}, {g.tracks + 1, NULL}};
  for (unsigned k = 0; k < 2; k++) {
    l01_view view = {0};
    CHECK(!l01_open(&g.snap, k, data, 2, &view));
    CHECK(audio_put(k ? &g.audio.right : &g.audio.left, view.pcm) == AUDIO_OK);
    l01_close(&view);
  }
  g.time += i == g.late ? 601 : 400;
  return 0;
}
int replay(unsigned patch, unsigned late) {
  CHECK(patch >= 1 && patch < BLOCKS && late <= BLOCKS);
  for (size_t k = 0; k < sizeof g; k++)
    ((unsigned char *)&g)[k] = 0;
  g.patch = patch;
  g.late = late;
  frame_source src;
  CHECK(frame_start(&src, 1, 0, 48000));
  g.tick = src.next;
  g.manager.cfg =
      (config255){catalog, 2, 6, 0x20001000, 32, install, now, NULL};
  CHECK(command_255(&g.manager, SELECT255, 9, NULL) == MISSING255);
  CHECK(!load(1));
  mm_arena arena;
  CHECK(mm_init(&arena, pool, 12) && st_init(&g.store, &arena));
  for (unsigned i = 0; i < 4; i++)
    CHECK(mm_bind(&arena, g.tracks + i, 2, 0, 0));
  CHECK(audio_bind(&g.audio.left, g.tracks + 2, 0) &&
        audio_bind(&g.audio.right, g.tracks + 3, 0));
  for (unsigned j = 0; j < BLOCKS * 32; j++) {
    int n = (int)(j % 160);
    int x = ((n < 80 ? n : 160 - n) - 40) * 40;
    media[2 * j] = (uint8_t)x;
    media[2 * j + 1] = (uint16_t)x >> 8;
  }
  CHECK(st_mount(&g.store, ST_PSRAM, media, sizeof media, false));
  CHECK(p24_open(&g.stream, &g.store, ring, sizeof ring, 0, BLOCKS, 48, 64,
                 false, false));
  for (unsigned k = 0; k < 200 && g.stream.state == P24_PRIME; k++)
    p24_service(&g.stream);
  CHECK(p24_arm(&g.stream, 0));
  p229_init(&g.synth, (p229_tables){p229_wave, p229_pitch});
  CHECK(!l01_prepare(&g.plan, &graph) &&
        !l01_start(&g.engine, &g.plan, &g.tick));
  CHECK(l01_request(&g.engine, 2) == L01_INVALID);
  CHECK(!hc_attach(&g.port, 42, 1, 48000) &&
        !panel_open(&g.panel, 42, 1, 15, 480));
  g.led = (px_view){g.rgb, 3, 3, 1, 1, PX_RGB, 0};
  px_view display = {g.display, 3, 3, 1, 1, PX_GRB, 0};
  CHECK(!px_init(&g.strip, PX_STRIP, &display, 255));
  mc_session session = {1, 1};
  mc_reset(&g.link, session);
  sched_plan lanes[2] = {0};
  for (int k = 0; k < 2; k++)
    lanes[k] = (sched_plan){.now = now,
                            .period = 1000,
                            .pb = 600,
                            .rr = 150,
                            .service = 100,
                            .margin = 50};
  lanes[0].count = 1;
  lanes[0].job[0] = (sched_job){&g.panel, {1, NULL, panel_turn, NULL}, 0, 150};
  lanes[1].count = 2;
  lanes[1].job[0] = (sched_job){&g.synth, {1, render, NULL, NULL}, 600, 0};
  lanes[1].job[1] = (sched_job){&g.stream, {1, NULL, prefetch, NULL}, 0, 150};
  CHECK(sched_init(&g.dispatch, lanes, &g.tick));
  for (unsigned i = 0; i < BLOCKS; i++) {
    CHECK(frame_next(&src, &g.tick));
    if (i == 2)
      CHECK(!route236(&g.manager.image, 1));
    if (i == 64) {
      CHECK(!load(2));
      CHECK(route236(&g.manager.image, 1) == ABI236);
    }
    CHECK(!l01_boundary(&g.engine, &g.tick, &g.snap));
    CHECK(g.snap.active == (i >= patch));
    for (unsigned k = 0; k < 2; k++)
      CHECK(mm_advance(g.tracks + k, i));
    CHECK(audio_begin(&g.audio.left, &g.tick) &&
          audio_begin(&g.audio.right, &g.tick));
    unsigned off = i == 2 || i == 80;
    mc_packet packet = {off ? 8 : 9, off ? 128 : 144, i < 4 ? 60 : 67, 90};
    mc_window m;
    CHECK(mc_usb_rx(&g.link, session, g.tick.block, &packet,
                    i == 0 || i == 4 || off) == MC_OK);
    CHECK(mc_get_midi(&g.link, session, MC_RX, &m) == MC_OK);
    sched_trace t, p;
    CHECK(sched_run(&g.dispatch, 1, &g.tick, m.count ? &m.event[0].data : NULL,
                    m.count, 100, &t));
    CHECK(!t.word[0] && t.count == 1 && t.deferred == (i == late) &&
          t.over == (i == late) && !t.miss);
    CHECK(g.turns == i + 1 - (i >= late));
    CHECK(sched_run(&g.dispatch, 0, &g.tick, NULL, 0, 100, &p) && !p.rr_word &&
          p.rr_id == 0);
    uint32_t colour;
    CHECK(!px_get(&display, 0, 0, &colour) &&
          colour == (g.snap.active ? 0xff9944u : 0x55ffccu));
    audio_result results[2];
    CHECK(audio_pull(&g.audio, pcm[i], results) && !results[0] && !results[1]);
    uint32_t r[] = {i * 32,        m.count ? m.event[0].data.status : 0,
                    g.snap.active, g.snap.revision,
                    colour,        g.manager.loaded,
                    g.sink,        t.cost[0],
                    t.deferred,    g.turns,
                    g.stream.used, g.stream.position};
    for (unsigned k = 0; k < 12; k++)
      rows[i][k] = r[k];
  }
  CHECK(g.stream.state == P24_DONE && !g.stream.misses && !g.stream.pending);
  end_pulse();
  CHECK(!command_255(&g.manager, STOP255, 0, NULL));
  return 0;
}
#ifndef __wasm__
int main(void) {
  for (unsigned mode = 0; mode < 3; mode++) {
    int rc = replay(mode == 2 ? 48 : 32, mode ? 16 : 96);
    if (rc) {
      fprintf(stderr, "failed at %d block %llu\n", rc,
              (unsigned long long)g.tick.block.first / 32);
      return 1;
    }
    for (unsigned i = 0; i < BLOCKS; i++) {
      for (unsigned k = 0; k < 12; k++)
        printf("%u,", rows[i][k]);
      for (unsigned k = 0; k < 64; k++)
        printf("%d%c", pcm[i][k], k == 63 ? '\n' : ',');
    }
  }
  fprintf(stderr, "state %zu cells %zu media %zu ring %zu\n", sizeof g,
          sizeof pool + sizeof install, sizeof media, sizeof ring);
}
#endif
