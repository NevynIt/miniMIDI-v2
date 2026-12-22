#pragma once
#include "audio.hpp"
#include "project.hpp"
// Optional full importer. Keep this adapter and its project at stable
// addresses. Re-prepare after re-opening a project, even when reusing identical
// names.
namespace mm161 {
class Imports {
  const Project &p;
  const uint32_t ticket;
  bool current() const { return ticket == p.token() && p.live(); }

public:
  explicit Imports(const Project &project)
      : p(project), ticket(project.token()) {}
  r134::IO io() {
    return {
        this,
        [](void *ctx, const char *name, r134::Stamp &s) {
          auto &a = *static_cast<Imports *>(ctx);
          auto entry = a.p.find(name);
          if (!entry || !a.current())
            return false;
          s = {entry->size, a.ticket};
          return true;
        },
        [](void *ctx, const char *name, uint32_t pos, uint8_t *d, unsigned n) {
          auto &a = *static_cast<Imports *>(ctx);
          return a.current() && a.p.read(name, pos, d, n);
        },
        [](void *ctx, uint32_t) {
          return static_cast<Imports *>(ctx)->current();
        }};
  }
};
} // namespace mm161
