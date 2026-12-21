// Numeric transport for the isolated test runner and web page only.
#include "restore.hpp"
#include <cstdio>
#include <cstring>
const char *mountDisk(bool restart, bool inserted);
const char *damage(unsigned kind);
void inject(unsigned i);
extern unsigned writes, seal;
namespace restore {
extern "C" const char *rehearse();
extern unsigned stats[10];
using r65::session;

extern "C" const char *action(unsigned op, unsigned arg) {
  switch (op) {
#ifdef R91_HOST
  case 0:
    return mountDisk(true, true);
#endif

  case 1:
    return stage() ? "ok" : "failed";
  case 2:
    return capture();
  case 3:
    return restore::load(Today, true);
  case 4:
    return preview(false, arg);
  case 5:
    return preview(true, Identity);
  case 6:
    return apply();
  case 7:
    invalidate();
    return "ok";
  case 8:
    return save(arg);
  case 9:
    return boot(arg == 0 ? Today : arg == 1 ? Mix : Snapshot);
  case 10:
    return restore::load(Mix, true);
  case 11:
    return rehearse();
#ifdef R91_HOST
  case 12:
    return damage(arg);
  case 13:
    inject(arg);
    return "ok";
  case 14:
    return mountDisk(false, arg != 0);
  case 15:
    session.playing = arg & 1;
    session.armed = arg & 2;
    return "ok";
#endif
  case 16: {
    auto t = session.edit;
    auto cc = arg >> 8;
    auto value = arg & 255;
    if (!t.extension[Schema] || value > 127)
      return "unmapped";
    if (cc == t.extension[CC])
      t.level = value;
    else if (cc == t.extension[CC + 1])
      t.monitor = value >> 5;
    else if (cc == t.extension[CC + 2])
      t.record = value >> 5;
    else
      return "unmapped";
    return result(r65::edit(t));
  }
#ifdef R91_SEED
  case 17:
    return provision() ? "ok" : "failed";
#endif
  }
  return "invalid";
}

#ifdef R91_HOST
static unsigned generation(const char *name) {
  for (unsigned i = 0; i < session.count; i++)
    if (!strcmp(session.entries[i].name, name))
      return session.entries[i].generation;
  return 0;
}
extern "C" const char *state() {
  static char buf[3072], rig[1024], next[1024];
  if (!proposed(next, sizeof next))
    strcpy(next, "null");
  auto &s = session;
  if (!playing.length || !s.edit.extension[Schema] ||
      !describe(rig, sizeof rig, s.edit))
    strcpy(rig, "null");
  std::snprintf(
      buf, sizeof buf,
      "{\"source\":\"%s\",\"generation\":%u,\"boot\":\"%s\",\"bootVersion\":%u,"
      "\"dirty\":%u,\"playing\":%u,\"armed\":%u,\"mounted\":%u,\"writable\":%u,"
      "\"plan\":%u,\"needs\":%u,\"writes\":%u,\"seal\":%u,\"snapshot\":%u,"
      "\"mix\":%u,"
      "\"rig\":%s,\"next\":%s,\"meter\":[%u,%u,%u,%u,%u,%u,%u,%u,%u,%u]}",
      s.source.name, s.source.generation, s.boot.name, s.boot.generation,
      s.dirty, s.playing, s.armed, s.mounted, s.writable, planned, dependencies,
      writes, seal, generation(Snapshot), generation(Mix), rig, next, stats[0],
      stats[1], stats[2], stats[3], stats[4], stats[5], stats[6], stats[7],
      stats[8], stats[9]);
  return buf;
}
#endif
} // namespace restore
