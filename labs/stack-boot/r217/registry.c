#include "registry.h"
uint32_t mr_id(unsigned slot, unsigned port) {
  return slot && slot <= MR_SLOTS && port <= MR_PORTS
             ? (slot - 1) * MR_GROUP + port + 1
             : 0;
}
const mr_node *mr_get(const mr_tree *t, mc_session k) {
  if (!k.id || k.id > MR_COUNT || !k.generation)
    return 0;
  const mr_node *n = &t->nodes[k.id - 1];
  return n->key.generation == k.generation ? n : 0;
}
uint64_t mr_match(const mr_tree *t, uint32_t required) {
  uint64_t bits = 0;
  for (unsigned i = 0; i < MR_COUNT; i++) {
    const mr_node *n = &t->nodes[i];
    if (n->key.generation && (n->device.caps & required) == required)
      bits |= UINT64_C(1) << i;
  }
  return bits;
}
mr_result mr_add(mr_tree *t, unsigned slot, unsigned port, mc_session parent,
                 mr_device d, mr_changes *out) {
  out->count = 0;
  unsigned id = mr_id(slot, port);
  if (!id || !d.caps || (d.caps & ~31u))
    return MR_INVALID;
  if (port) {
    if (!d.vid)
      return MR_INVALID;
    if (parent.id != mr_id(slot, 0) || !mr_get(t, parent))
      return MR_STALE;
  } else {
    if (!d.uid || parent.id || parent.generation)
      return MR_INVALID;
    for (unsigned i = 0; i < MR_COUNT; i += MR_GROUP)
      if (t->nodes[i].key.generation && t->nodes[i].device.uid == d.uid)
        return MR_BUSY;
  }
  mr_node *n = &t->nodes[id - 1];
  if (n->key.generation)
    return MR_BUSY;
  if (t->serial == UINT32_MAX)
    return MR_EXHAUSTED;
  n->key = (mc_session){id, ++t->serial};
  n->device = d;
  out->attached = 1;
  out->event[0] = *n;
  out->count = 1;
  return MR_OK;
}
mr_result mr_remove(mr_tree *t, mc_session k, mr_changes *out) {
  out->count = 0;
  if (!mr_get(t, k))
    return MR_STALE;
  out->attached = 0;
  unsigned first = k.id - 1;
  unsigned count = first % MR_GROUP ? 1 : MR_GROUP;
  while (count) {
    mr_node *n = &t->nodes[first + --count];
    if (n->key.generation) {
      out->event[out->count++] = *n;
      n->key = (mc_session){0, 0};
    }
  }
  return MR_OK;
}
