#include "registry.h"
static mr_tree tree;
static mr_changes events;
static mc_session old;
static mc_link link;
static unsigned action;
unsigned field(unsigned i) {
  if (i == 0)
    return events.count;
  if (i == 1)
    return events.attached;
  if (i == 2)
    return (unsigned)mr_match(&tree, MR_MIDI);
  if (i == 3)
    return (unsigned)mr_match(&tree, MR_COMPUTE);
  if (i == 4)
    return action;
  if (i >= 5 && i < 15) {
    unsigned j = (i - 5) / 2;
    if (j < events.count)
      return i % 2 ? events.event[j].key.id : events.event[j].key.generation;
  }
  return 0;
}
unsigned step(unsigned a) {
  action = a;
  events.count = events.attached = 0;
  if (a == 8) {
    static const mc_frame f = {.size = 1};
    return mc_put_bytes(&link, old, MC_RX, &f) == MC_DOWN ? MR_STALE : MR_OK;
  }
  if (a == 9)
    return mr_remove(&tree, old, &events);
  if (a > 7)
    return MR_INVALID;
  unsigned slot = a < 4 ? 1 : 3, port = a % 2;
  unsigned i = mr_id(slot, port) - 1;
  mr_result r;
  if (a & 2)
    r = mr_remove(&tree, tree.nodes[i].key, &events);
  else {
    mc_session parent = {0, 0};
    mr_device d = {100 + slot, 0, 0, MR_COMPUTE};
    if (port) {
      parent = tree.nodes[i - 1].key;
      d = (mr_device){0, 0x1209, 0x217, MR_MIDI | MR_CDC};
    }
    r = mr_add(&tree, slot, port, parent, d, &events);
  }
  for (unsigned j = 0; j < events.count; j++) {
    mc_session k = events.event[j].key;
    if (k.id == 2) {
      if (!events.attached) {
        old = k;
        k = (mc_session){0, 0};
      }
      mc_reset(&link, k);
    }
  }
  return r;
}
#ifdef NATIVE
#include <stdio.h>
int main(void) {
  unsigned a;
  while (scanf("%u", &a) == 1) {
    printf("%u,%u", a, step(a));
    for (unsigned i = 0; i < 15; i++)
      printf(",%u", field(i));
    puts("");
  }
}
#endif
