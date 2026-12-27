#include "scene.h"
static rig live, restarted;
static controls panel;
static unsigned char media[SIZE];
int rows[128][8];
int replay(unsigned mode) {
  if (mode > 2)
    return -1;
  format_fixture(media);
  if (!mount_fixture(&live, media, false) || !init_controls(&panel) ||
      drive(&live) != L08_EMPTY)
    return -1;
  for (unsigned i = 1; i <= 2; i++) {
    if (!save_fixture(&live, &panel, media, i) || drive(&live) != L08_SAVED ||
        !change(&panel, i, 41 + i * 24))
      return -1;
  }
  if (!save_fixture(&live, &panel, media, 3) || !change(&panel, 3, 111))
    return -1;
  l08_service *s = &live.s;
  for (unsigned i = 0; i < 128; i++) {
    unsigned phase = s->phase;
    if (phase == L08_SYNC && mode == 1)
      live.h.fail_next = true;
    if (phase == L08_COMMIT && mode == 2)
      live.h.fail_next = true;
    l08_step(s);
    if (!mount_fixture(&restarted, media, false) ||
        drive(&restarted) != L08_PREPARED)
      return -1;
    l08_service *recovery = &restarted.s;
    int *v = rows[i];
    v[0] = i;
    v[1] = phase;
    v[2] = s->phase;
    v[3] = s->generation;
    v[4] = recovery->generation;
    v[5] = recovery->image.snapshot.values[0];
    v[6] = recovery->image.refs[1].name[5] - '0';
    v[7] = panel.state.values[0];
    if (v[4] < 2 || v[4] > 3 || v[6] != v[4] || v[5] != 41 + 24 * (v[4] - 1) ||
        v[7] != 111)
      return -1;
    if (!l08_busy(s))
      return (int)i + 1;
  }
  return -1;
}
#ifdef HOST
#include <assert.h>
#include <stdio.h>
int main(void) {
  puts("mode,turn,before,after,acknowledged,recovered,level,take,live");
  for (unsigned m = 0; m < 3; m++) {
    int n = replay(m);
    assert(n > 0);
    assert(rows[n - 1][2] == (m ? L08_IO : L08_SAVED));
    assert(rows[n - 1][4] == (m == 1 ? 2 : 3));
    for (int i = 0; i < n; i++) {
      printf("%u", m);
      for (int k = 0; k < 8; k++)
        printf(",%d", rows[i][k]);
      puts("");
    }
  }
}
#endif
#ifdef __wasm__
void *memset(void *p, int c, __SIZE_TYPE__ n) {
  unsigned char *d = p;
  while (n--)
    *d++ = (unsigned char)c;
  return p;
}
#endif
#ifdef __wasm__
void *memcpy(void *p, const void *q, __SIZE_TYPE__ n) {
  for (unsigned i = 0; i < n; i++)
    ((unsigned char *)p)[i] = ((const unsigned char *)q)[i];
  return p;
}
#endif
