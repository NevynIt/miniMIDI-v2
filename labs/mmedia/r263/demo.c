#include "catalog.h"
static const item263 items[] = {
#include "items.inc"
};
static catalog263 cat;
static ticket263 previous;
static unsigned readyCount;
enum {
  BOOT,
  CHOOSE,
  LOAD,
  COMMIT,
  MISSING,
  WRONG,
  LATE,
  REMOUNT,
  CANCEL,
  STOP
};
unsigned act263(unsigned op, unsigned index) {
  ticket263 t = cat.pending.ticket;
  if (op == BOOT) {
    cat = (catalog263){0};
    previous = (ticket263){0};
    readyCount = 0;
    return mount263(&cat, items, 5, 1);
  }
  if (op == CHOOSE) {
    if (index >= 5)
      return INVALID263;
    previous = t;
    call263 call = {&cat, cat.generation};
    fw_entries entries = {FW_VERSION, 0, 0, select263};
    readyCount = 0;
    return entries.call(&call, items[index].id);
  }
  if (op == REMOUNT) {
    previous = t;
    readyCount = 0;
    return mount263(&cat, items, 5, cat.generation + 1);
  }
  if (op == COMMIT)
    return commit263(&cat, t);
  if (op == STOP)
    return stop263(&cat, cat.active.ticket);
  if (op == CANCEL)
    return cancel263(&cat, t);
  if (op == LATE)
    return supply263(&cat, previous, 0, 0, 0);
  if (!cat.candidate || readyCount >= cat.candidate->parts)
    return INVALID263;
  if (op == MISSING)
    return supply263(&cat, t, readyCount, 0, 0);
  if (op != LOAD && op != WRONG)
    return INVALID263;
  digest263 d = cat.candidate->digest[readyCount];
  if (op == WRONG)
    d.hash[31] ^= 1;
  result263 result =
      supply263(&cat, t, readyCount, &d, t.id * 10 + readyCount + 1);
  if (result == OK263)
    readyCount++;
  return result;
}
unsigned state263(unsigned field) {
  switch (field) {
  case 0:
    return cat.generation;
  case 1:
    return cat.active.ticket.id;
  case 2:
    return cat.active.ticket.generation;
  case 3:
    return cat.pending.ticket.id;
  case 4:
    return cat.pending.ticket.serial;
  case 5:
    return cat.candidate ? readyCount : 0;
  case 6:
    return cat.candidate ? cat.candidate->parts : 0;
  case 7:
    return ready263(&cat, cat.pending.ticket);
  default:
    return cat.active.module;
  }
}
