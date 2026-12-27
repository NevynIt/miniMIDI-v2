#include "values.h"
static _Alignas(64) mm_cell cells[2];
static int32_t rows[5][6];
static const spec224 map[] = {
    {"Glass.colour", 0, 4800, 2400, FIXED224, BASIS224},
    {"Echo.feedback", 0, 7200, 4200, FIXED224, BASIS224},
    {"Bus.pan", -10000, 10000, 0, FIXED224, PAN224}};
static void capture(unsigned i, const bank224 *b, result224 rc) {
  snapshot224 s;
  snapshot_get224(b, &s);
  rows[i][0] = s.revision;
  rows[i][1] = s.stamp.writer;
  for (unsigned k = 0; k < 3; k++)
    rows[i][k + 2] = s.values[k];
  rows[i][5] = rc;
}
static int scale(int x, int span, int lo, int hi) {
  int n = x * hi + (span - x) * lo;
  return n < 0 ? -((-n + span / 2) / span) : (n + span / 2) / span;
}
int32_t *render(unsigned knob, unsigned cc, unsigned reverse,
                unsigned partial) {
  if (knob > 127 || cc > 127)
    return 0;
  mm_arena a;
  bank224 local, peer;
  if (!mm_init(&a, cells, 2) || init224(&local, &a, map, 3, 5) ||
      init224(&peer, &a, map, 3, 5))
    return 0;
  for (unsigned i = 0; i < 3; i++) {
    unsigned source = i == 0 ? 1 : reverse ? 4 - i : i + 1;
    int x = i ? scale(knob, 127, -10000, 10000) : -6000;
    write224 w[] = {
        {0, FIXED224, BASIS224, scale(x + 10000, 20000, 400, 4400)},
        {1, FIXED224, BASIS224, scale(x + 10000, 20000, 7200, 1200)},
        {2, FIXED224, PAN224, x}};
    if (source == 3)
      w[0].value = scale(cc, 127, 0, 4800);
    result224 rc =
        set224(&local, (stamp224){24, i, source}, w, source == 3 ? 1 : 3);
    capture(i, &local, rc);
  }
  snapshot224 snap;
  snapshot_get224(&local, &snap);
  if (partial)
    snap.count--;
  result224 rc = receive224(&peer, (stamp224){120, 0, 4}, &snap);
  capture(3, &peer, rc);
  snap.count = 3;
  rc = receive224(&peer, (stamp224){152, 0, 4}, &snap);
  capture(4, &peer, rc);
  return rows[0];
}
