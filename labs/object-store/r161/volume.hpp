#pragma once
#include "project.hpp"
#include "storage.hpp"
// Borrow one read-only R138 Store and open project handle.
namespace mm161 {
struct VolumeFile {
  files::Store &v;
  files::File file{};
  uint32_t generation = 0;
  bool open(const char *path) {
    if (generation == UINT32_MAX || file.epoch || !v.open(file, path))
      return false;
    ++generation;
    return true;
  }
  bool close() { return v.close(file); }
  Source source() {
    return {this, file.size(), generation,
            [](void *ctx) {
              auto &a = *static_cast<VolumeFile *>(ctx);
              return a.file.epoch && a.v.valid(a.file.epoch) ? a.generation
                                                             : 0u;
            },
            [](void *ctx, uint32_t pos, uint8_t *d, unsigned n) {
              auto &a = *static_cast<VolumeFile *>(ctx);
              return a.v.at(a.file, pos, d, n);
            }};
  }
};
} // namespace mm161
