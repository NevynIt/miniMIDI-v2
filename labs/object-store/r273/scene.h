#ifndef L08_FIXTURE
#define L08_FIXTURE
#include "project273.h"
typedef struct {
  _Alignas(64) mm_cell cells[4];
  st_store h;
  vf_volume v;
  l08_service s;
} rig;
typedef struct {
  _Alignas(64) mm_cell cells[4];
  action_hub hub;
  action_peer peer;
  action_state state;
} controls;
static bool level(uint32_t old, uint32_t value, uint32_t *out) {
  (void)old;
  *out = value;
  return value <= 127;
}
static action_spec specs[] = {{12, 41, level}, {77, 1, level}};
static bool init_controls(controls *c) {
  mm_arena a;
  return mm_init(&a, c->cells, 4) && action_init(&c->hub, &a, 9, specs, 2) &&
         action_connect(&c->hub, 0, &c->peer, &c->state);
}
static bool change(controls *c, unsigned seq, unsigned val) {
  action_request r = {c->peer, seq, c->state.revision, 12, val};
  action_result result;
  if (action_submit(&c->hub, r) != L03_QUEUED ||
      action_step(&c->hub, &result) != L03_APPLIED)
    return false;
  c->state = result.state;
  return true;
}
#define SIZE 1920
static bool mount_fixture(rig *r, unsigned char *media, bool missing) {
  mm_arena a;
  return mm_init(&a, r->cells, 4) && st_init(&r->h, &a) &&
         st_mount(&r->h, media ? ST_SRAM : ST_FILE, media, SIZE, true) &&
         vf_init(&r->v, &r->h) &&
         vf_define(&r->v, "Kit/Hat", 640, 512, 512, false, 0) &&
         vf_define(&r->v, "Take/1", 1152, 256, 256, false, 0) &&
         vf_define(&r->v, "Take/2", 1408, 256, 256, false, 0) &&
         (missing || vf_define(&r->v, "Take/3", 1664, 256, 256, false, 0)) &&
         l08_begin(&r->s, &r->v, 0);
}
static void format_fixture(unsigned char *p) {
  for (unsigned i = 0; i < SIZE; i++)
    p[i] = i < 640 ? 0 : (unsigned char)(13 * i + (i >> 7) + 5);
}
static bool save_fixture(rig *r, controls *c, unsigned char *p, unsigned take) {
  l08_ref refs[] = {
      {"Kit/Hat", L08_ASSET, 512, l08_crc(p + 640, 512)},
      {"Take/1", L08_TAKE, 256, l08_crc(p + 896 + 256 * take, 256)},
      {"Take/1", L08_UNDO, 256, l08_crc(p + 896 + 256 * (take - 1), 256)}};
  refs[1].name[5] = '0' + take;
  refs[2].name[5] = '0' + take - 1;
  return l08_save(&r->s, &c->hub, c->peer, refs, take == 1 ? 2 : 3);
}
static l08_phase drive(rig *r) {
  for (int i = 0; i < 512 && l08_busy(&r->s); i++)
    l08_step(&r->s);
  return r->s.phase;
}
#endif
