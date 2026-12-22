#pragma once
#include "project.hpp"
// Separate small MMP1 for device-local boot preferences. Call only when
// the user selects an already validated project as the startup project.
namespace mm161 {
inline bool useAtBoot(Sink inactive, uint32_t revision, const char *name,
                      const Project &verified) {
  if (!verified.live() || !safeName(name))
    return false;
  Builder b(inactive, revision);
  return b.add("boot", name, strlen(name) + 1) && b.finish();
}
inline bool bootName(const Project &selection, char (&out)[36]) {
  auto e = selection.find("boot");
  if (!e || e->size > 36 || e->size < 2 ||
      !selection.read("boot", 0, out, e->size))
    return false;
  return !out[e->size - 1] && strlen(out) + 1 == e->size && safeName(out);
}
} // namespace mm161
