#include "file238.h"
#include "scene.h"
#include <assert.h>
#include <string.h>
static rig r, b;
static controls c, q;
static unsigned char media[SIZE], old[SIZE], cut[SIZE];
static void recovered(unsigned gen) {
  assert(drive(&b) == L08_PREPARED && b.s.generation == gen);
  l08_image *m = &b.s.image;
  assert(m->snapshot.values[0] == (gen == 2 ? 65 : 89) &&
         m->snapshot.revision == gen - 1 && m->snapshot.values[1] == 1);
  assert(m->count == 3 && !strcmp(m->refs[0].name, "Kit/Hat") &&
         m->refs[1].kind == L08_TAKE && m->refs[2].kind == L08_UNDO);
  assert(!strcmp(m->refs[1].name, gen == 2 ? "Take/2" : "Take/3") &&
         !strcmp(m->refs[2].name, gen == 2 ? "Take/1" : "Take/2"));
}
static void pump(FILE *f) {
  for (int i = 0; i < 512 && l08_busy(&b.s); i++) {
    l08_step(&b.s);
    st_worker(&b.h, st_stdio, f);
  }
  assert(!l08_busy(&b.s));
}
int main(void) {
  format_fixture(media);
  assert(init_controls(&c) && mount_fixture(&r, media, false) &&
         drive(&r) == L08_EMPTY);
  assert(save_fixture(&r, &c, media, 1) && drive(&r) == L08_SAVED);
  assert(change(&c, 1, 65) && save_fixture(&r, &c, media, 2) &&
         drive(&r) == L08_SAVED);
  memcpy(old, media, SIZE);
  assert(change(&c, 2, 89) && save_fixture(&r, &c, media, 3) &&
         !l08_recall(&r.s) && change(&c, 3, 111));
  assert(drive(&r) == L08_SAVED && l08_recall(&r.s) &&
         drive(&r) == L08_PREPARED);
  mm_arena a;
  action_spec rev[] = {specs[1], specs[0]};
  assert(mm_init(&a, q.cells, 4));
  assert(!l08_prepare(&r.s, &q.hub, &a, 77, rev, 1));
  assert(l08_prepare(&r.s, &q.hub, &a, 77, rev, 2));
  assert(!action_read(&q.hub, c.peer, &q.state) &&
         action_connect(&q.hub, 0, &q.peer, &q.state));
  assert(!q.state.revision && q.state.values[1] == 89 &&
         q.state.values[0] == 1 && c.state.values[0] == 111);
  assert(!memcmp(media, old, 320) &&
         !memcmp(media + 640, old + 640, SIZE - 640));
  for (unsigned i = 0; i <= 320; i++) {
    memcpy(cut, old, SIZE);
    cut[639] = 0;
    memcpy(cut + 320, media + 320, i);
    assert(mount_fixture(&b, cut, false));
    recovered(i == 320 ? 3 : 2);
    if (i < 320) {
      memcpy(cut, media, SIZE);
      cut[320 + i] ^= 1;
      assert(mount_fixture(&b, cut, false));
      recovered(2);
    }
  }
  assert(mount_fixture(&b, media, true) && drive(&b) == L08_MISSING);
  memcpy(cut, media, SIZE);
  cut[640] ^= 1;
  assert(mount_fixture(&b, cut, false) && drive(&b) == L08_CHANGED);
  memcpy(cut, media, SIZE);
  cut[324] = 2;
  unsigned crc = l08_crc(cut + 320, 312);
  for (int i = 0; i < 4; i++)
    cut[632 + i] = crc >> (8 * i);
  assert(mount_fixture(&b, cut, false) && drive(&b) == L08_UNSUPPORTED);
  cut[319] = cut[639] = 0;
  assert(mount_fixture(&b, cut, false) && drive(&b) == L08_CORRUPT);
  FILE *f = tmpfile();
  assert(f && fwrite(old, 1, SIZE, f) == SIZE &&
         mount_fixture(&b, NULL, false));
  for (int i = 0; i < 400; i++)
    l08_step(&b.s);
  assert(l08_busy(&b.s));
  pump(f);
  recovered(2);
  assert(init_controls(&c) && change(&c, 1, 65) && change(&c, 2, 89) &&
         save_fixture(&b, &c, old, 3));
  pump(f);
  assert(b.s.phase == L08_SAVED && mount_fixture(&b, NULL, false));
  pump(f);
  recovered(3);
  rewind(f);
  assert(fread(cut, 1, SIZE, f) == SIZE && !memcmp(cut, media, SIZE) &&
         !fclose(f));
  puts("PASS prepared ID reorder, isolated epoch, 321 prefixes, 320 "
       "single-byte faults, missing/changed/version/corrupt, 400 stalled "
       "polls, file restart byte match");
}
