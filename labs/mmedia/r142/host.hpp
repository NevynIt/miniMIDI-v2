#pragma once
#include "audio.hpp"
#include <cassert>
#include <cstdio>
#include <sys/stat.h>
namespace r142 {
inline r134::IO host() {
  return {
      nullptr,
      [](void *, const char *path, r134::Stamp &s) {
        struct stat f {};
        if (stat(path, &f) || !S_ISREG(f.st_mode) || f.st_size > UINT32_MAX)
          return false;
        s = {uint32_t(f.st_size), 1};
        return true;
      },
      [](void *, const char *path, uint32_t offset, uint8_t *d, unsigned n) {
        auto f = fopen(path, "rb");
        if (!f)
          return false;
        bool ok = n <= r134::Chunk && !fseek(f, offset, SEEK_SET) &&
                  fread(d, 1, n, f) == n;
        fclose(f);
        return ok;
      },
      nullptr};
}
} // namespace r142
