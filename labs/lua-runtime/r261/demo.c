#ifdef NDEBUG
#error Fixture assertions must be enabled
#endif
#include "console261.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#define API EMSCRIPTEN_KEEPALIVE
#else
#define API
#endif
static _Alignas(64) mm_cell cells[AQ_DEPTH];
static action_hub hub;
static action_peer peer, other;
static mc_link link;
static mc_session session;
static i11_console c;
static unsigned rows[48][9], count;
static char reply[65];
static const struct {
  unsigned frame, key, vel;
} notes[] = {
#include "notes.inc"
};
static unsigned frame, index_note, hash, held;
static void block(void) {
  if (index_note < 64 && notes[index_note].frame < frame + 32) {
    unsigned i = index_note++;
    assert(notes[i].frame >= frame);
    assert(notes[i].vel ? !held : held == notes[i].key);
    held = notes[i].vel ? notes[i].key : 0;
    hash = (hash ^ notes[i].frame) * 16777619u;
    hash = (hash ^ notes[i].key) * 16777619u;
    hash = (hash ^ notes[i].vel) * 16777619u;
  }
  frame += 32;
}
static void record(unsigned code) {
  assert(count < 48 && c.used <= I11_HEAP && (c.vm || !c.used));
  unsigned data[] = {
      frame, code, c.turns, !!c.vm, c.pending, hub.state.values[0], hub.state.revision, index_note, held};
  memcpy(rows[count++], data, sizeof data);
}
static bool clamp(unsigned old, unsigned v, unsigned *out) {
  (void)old;
  *out = v > 100 ? 100 : v;
  return true;
}
static void reset(void) {
  i11_detach(&c);
  frame = count = index_note = held = 0;
  hash = 2166136261u;
  reply[0] = 0;
  session = (mc_session){1, session.generation + 1};
  mc_reset(&link, session);
  action_state s;
  mm_arena arena;
  const action_spec spec = {1, 12, clamp};
  assert(mm_init(&arena, cells, AQ_DEPTH) && action_init(&hub, &arena, session.generation, &spec, 1));
  assert(action_connect(&hub, 0, &peer, &s) && action_connect(&hub, 1, &other, &s));
  assert(i11_attach(&c, &link, session, &hub, peer));
}
static void feed(const char *line) {
  mc_lines lines = {0};
  unsigned used = 0, n = strlen(line);
  assert(n <= 64 && mc_feed(&link, session, &lines, (const uint8_t *)line, n, &used) == MC_OK &&
         used == n);
}
static int turn(bool performance) {
  int s = i11_step(&c, performance);
  record(s);
  block();
  return s;
}
static void drain(void) {
  mc_frame f;
  assert(mc_get_bytes(&link, session, MC_TX, &f) == MC_OK);
  memcpy(reply, f.data, f.size);
  reply[f.size] = 0;
  if (f.size && reply[f.size - 1] == '\n') reply[f.size - 1] = 0;
}
static void service(void) {
  action_result r;
  action_status s = action_step(&hub, &r);
  assert(s != L03_IDLE && s != L03_ERROR);
  bool accepted = i11_feedback(&c, &r);
  assert(!i11_feedback(&c, &r));
  record(accepted ? 20 : 21);
  block();
}
static const char *scripts[] = {
    "return send(123)", "while true do end", "local x='1234' for i=1,20 do x=x..x end",
    "return slow()",    "return send(123)",  "return 6*7",
    "return send(123)", "return send(123)",  "return 6*7",
    "return send(123)"};
API const char *source261(unsigned i) {
  return i < 10 ? scripts[i] : "";
}
API const char *reply261(void) {
  return reply;
}
API unsigned metric261(unsigned row, unsigned col) {
  return row < count && col < 9 ? rows[row][col] : 0;
}
API unsigned peak261(void) {
  return c.peak;
}
API unsigned hash261(void) {
  return hash;
}
API unsigned demo261(unsigned id) {
  if (id >= 10) return 0;
  reset();
  char line[65];
  snprintf(line, sizeof line, "%s\n", scripts[id]);
  feed(line);
  if (id == 4 || id == 9)
    for (unsigned j = 0; j < (id == 4 ? 4u : 1u); j++)
      assert(action_submit(&hub, (action_request){other, j + 1, 0, 1, 88}) == L03_QUEUED);
  if (id == 5) assert(turn(true) == I_PERFORMANCE && !c.vm && !c.used);
  if (id == 8)
    for (unsigned i = 0; i < MC_DEPTH; i++)
      assert(mc_put_bytes(&link, session, MC_TX, &(mc_frame){1, {'X'}}) == MC_OK);
  assert(turn(false) == I_LOADED);
  if (id == 7) assert(turn(true) == I_PERFORMANCE && c.vm && !c.turns);
  int s = turn(false);
  while (s == I_SLICE)
    s = turn(false);
  if (id == 4) {
    assert(s == I_BUSY && turn(false) == I_SENT);
    drain();
    assert(!strcmp(reply, "BUSY"));
    for (unsigned i = 0; i < AQ_DEPTH; i++)
      service();
    feed(line);
    assert(turn(false) == I_LOADED);
    s = turn(false);
  }
  if (s == I_WAIT) {
    assert(turn(false) == I_WAIT);
    if (id == 6) {
      i11_detach(&c);
      record(22);
      service();
      assert(hub.state.values[0] == 12);
    } else {
      if (id == 9) service();
      service();
      s = turn(false);
    }
  }
  if (id != 6) {
    if (id == 8) {
      assert(turn(false) == I_TX_BUSY);
      for (unsigned i = 0; i < MC_DEPTH; i++)
        drain();
    }
    assert(turn(false) == I_SENT);
    drain();
    const char *expected[] = {"OK 100", "LIMIT", "MEMORY", "DENIED", "OK 100",
                              "OK 42",  "",      "OK 100", "OK 42",  "STALE"};
    assert(!strcmp(reply, expected[id]));
  }
  assert(!c.vm && !c.used && held == 50);
  i11_detach(&c);
  record(23);
  while (frame + 32 <= 845505)
    block();
  assert(index_note == 32 && !held);
  record(24);
  while (frame < 1691010)
    block();
  assert(index_note == 64 && !held);
  record(25);
  return count;
}
#ifndef __EMSCRIPTEN__
static void recovery(void) {
  reset();
  assert(turn(false) == I_IDLE && !c.vm);
  feed("while true do end\n");
  assert(turn(false) == I_LOADED);
  for (unsigned i = 1; i < I11_TURNS; i++)
    assert(turn(false) == I_SLICE);
  assert(turn(false) == I_LIMIT && !c.used && turn(false) == I_SENT);
  drain();
  feed("return (\n");
  assert(turn(false) == I_ERROR);
  assert(!c.vm && !c.used && turn(false) == I_SENT);
  drain();
  assert(!strcmp(reply, "ERROR"));
  feed("return 42\n");
  assert(turn(false) == I_LOADED && turn(false) == I_DONE && turn(false) == I_SENT);
  drain();
  assert(!strcmp(reply, "OK 42"));
  feed("return send(57)\n");
  assert(turn(false) == I_LOADED && turn(false) == I_WAIT);
  mc_reset(&link, (mc_session){1, session.generation + 1});
  assert(turn(false) == I_STALE && !c.vm && !c.used && !c.link);
  service();
  assert(hub.state.values[0] == 12);
  fprintf(stderr, "PASS same-session recovery after runaway and syntax error, link reset invalidates "
                  "queued action\n");
}
int main(void) {
  recovery();
  unsigned ref = 0;
  for (unsigned i = 0; i < 10; i++) {
    unsigned n = demo261(i);
    if (!i) ref = hash;
    assert(hash == ref);
    fprintf(stderr, "case %u peak %zu bytes, released %zu live\n", i, c.peak, c.used);
    for (unsigned j = 0; j < n; j++) {
      printf("%u", i);
      for (unsigned k = 0; k < 9; k++)
        printf(",%u", rows[j][k]);
      puts("");
    }
    printf("%s,%u\n", reply, hash);
  }
  fprintf(stderr, "host adapter %zu bytes\n", sizeof c);
}
#endif
