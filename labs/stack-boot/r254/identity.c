#include "boot205.h"
#include "registry.h"
// Single-controller fixture. Retain the registry serial across worker resets.
static mr_tree tree;
static b205 boot;
static void quiet(void *p) { (void)p; }
static int serial(void *p) {
  (void)p;
  return 1;
}
static const b205_profile *resident(void *p) {
  (void)p;
  return 0;
}
int commission(void) {
  b205_hal hal = {0, quiet, serial, resident, quiet};
  b205_boot(&boot, hal, B205_PICO2, 0);
  if (boot.state != B205_COMMISSION)
    return 0;
  for (const char *s = "set 1 2 1 0\n"; *s; s++)
    b205_byte(&boot, *s);
  return boot.state == B205_READY && boot.plan == 1;
}
unsigned enroll(unsigned slot, unsigned uid) {
  if (boot.state != B205_READY || slot < 1 || slot > 3)
    return 0;
  mr_changes out;
  if (mr_add(&tree, slot, 0, (mc_session){0},
             (mr_device){uid, 0, 0, MR_COMPUTE}, &out) != MR_OK)
    return 0;
  return out.event[0].key.generation;
}
int retire(unsigned slot, unsigned generation) {
  mr_changes out;
  return mr_remove(&tree, (mc_session){mr_id(slot, 0), generation}, &out) ==
         MR_OK;
}
int current(unsigned slot, unsigned generation) {
  return mr_get(&tree, (mc_session){mr_id(slot, 0), generation}) != 0;
}
