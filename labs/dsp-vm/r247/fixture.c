#include "fixture.h"
static int tri(unsigned i) {
  int x = i % 1200;
  return (x < 600 ? x : 1200 - x) - 300;
}
bool load247(fixture247 *f) {
  for (unsigned i = 0; i < 1200; i++) {
    pack230(f->reed + i * 2, 2, tri(i * 11) * 24 + tri(i * 33) * 6);
    pack230(f->glass + i * 3, 3, tri(i * 22) * 18 + tri(i * 55) * 9);
  }
  zone247 z = {{f->reed, sizeof f->reed, 1200, 2, 1, 0},
               48000,
               0,
               1200,
               0,
               0,
               0,
               69,
               45,
               93,
               1,
               127};
  if (!prepare247(f->zones, &z))
    return false;
  z.pcm = (view230){f->glass, sizeof f->glass, 1200, 3, 1, 0};
  z.soft = 90;
  if (!prepare247(f->zones + 1, &z))
    return false;
  z.soft = 1;
  z.program = 10;
  if (!prepare247(f->zones + 2, &z))
    return false;
  z.drum = 1;
  z.program = 0;
  z.root = z.low = z.high = 36;
  z.end = 0;
  return prepare247(f->zones + 3, &z);
}
