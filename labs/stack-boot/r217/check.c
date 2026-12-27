#include "registry.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
  mr_tree t = {0};
  mr_changes out;
  mc_session zero = {0}, first = {0}, last = {0};
  mr_device usb = {0, 0x1209, 0x217, MR_MIDI | MR_CDC};
  assert(!mr_id(0, 0) && !mr_id(9, 0) && !mr_id(1, 5));
  assert(mr_add(&t, 0, 1, zero, usb, &out) == MR_INVALID);
  assert(mr_add(&t, 1, 1, zero, usb, &out) == MR_STALE);
  for (unsigned s = 1; s <= 8; s++) {
    mr_device board = {s, 0, 0, MR_COMPUTE};
    assert(mr_add(&t, s, 0, zero, board, &out) == MR_OK);
    mc_session parent = out.event[0].key;
    if (s == 1) {
      first = parent;
      assert(mr_add(&t, 2, 0, zero, board, &out) == MR_BUSY);
      assert(mr_add(&t, 2, 1, parent, usb, &out) == MR_STALE);
    }
    for (unsigned p = 1; p <= 4; p++) {
      assert(mr_add(&t, s, p, parent, usb, &out) == MR_OK);
      last = out.event[0].key;
      assert(mr_get(&t, last)->device.vid == usb.vid);
    }
  }
  assert(last.id == 40 && t.serial == 40 &&
         mr_match(&t, 0) == ((UINT64_C(1) << 40) - 1));
  assert(__builtin_popcountll(mr_match(&t, MR_MIDI | MR_CDC)) == 32);
  assert(mr_remove(&t, first, &out) == MR_OK && !out.attached &&
         out.count == 5);
  for (unsigned i = 0; i < 5; i++)
    assert(out.event[i].key.id == 5 - i && !mr_get(&t, out.event[i].key));
  assert(mr_get(&t, last));
  t.serial = UINT32_MAX - 1;
  mr_device b = {1, 0, 0, MR_COMPUTE};
  assert(mr_add(&t, 1, 0, zero, b, &out) == MR_OK);
  mc_session next = out.event[0].key;
  assert(mr_add(&t, 1, 1, first, usb, &out) == MR_STALE);
  assert(mr_add(&t, 1, 1, next, usb, &out) == MR_EXHAUSTED && !out.count);
  assert(mr_remove(&t, first, &out) == MR_STALE && mr_get(&t, next));
  printf("40 nodes, 32 duplicate peers, cascade, stale parent, wrap refusal "
         "OK. Tree %zu bytes, batch %zu bytes\n",
         sizeof t, sizeof out);
}
