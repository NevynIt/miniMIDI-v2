#pragma once
#include "project.hpp"
#include <climits>
#include <cstdio>

namespace mm161 {
// Keep the address stable. One cursor and owner. Close invalidates all borrows.
class File {
  FILE *fp = nullptr;
  uint32_t length = 0, generation = 0;
  bool seek(uint32_t pos) {
    return fp && pos <= uint32_t(LONG_MAX) &&
           std::fseek(fp, long(pos), SEEK_SET) == 0;
  }

public:
  File() = default;
  File(const File &) = delete;
  File &operator=(const File &) = delete;
  ~File() { close(); }
  bool open(const char *path, bool create = false) {
    if (fp || generation == UINT32_MAX)
      return false;
    fp = std::fopen(path, create ? "wb+x" : "rb");
    if (!fp)
      return false;
    ++generation;
    if (std::fseek(fp, 0, SEEK_END)) {
      close();
      return false;
    }
    long n = std::ftell(fp);
    if (n < 0 || uint64_t(n) > UINT32_MAX) {
      close();
      return false;
    }
    length = uint32_t(n);
    return true;
  }
  bool close() {
    auto f = fp;
    fp = nullptr;
    return !f || !std::fclose(f);
  }
  Source source() {
    return {this, length, generation,
            [](void *p) {
              auto &a = *static_cast<File *>(p);
              return a.fp ? a.generation : 0u;
            },
            [](void *p, uint32_t pos, uint8_t *d, unsigned n) {
              auto &a = *static_cast<File *>(p);
              return a.seek(pos) && std::fread(d, 1, n, a.fp) == n;
            }};
  }
  Sink sink() {
    return {this, uint32_t(LONG_MAX),
            [](void *p, uint32_t off, const uint8_t *d, unsigned n) {
              auto &a = *static_cast<File *>(p);
              if (!a.seek(off) || std::fwrite(d, 1, n, a.fp) != n)
                return false;
              if (off + n > a.length)
                a.length = off + n;
              return true;
            },
            [](void *p) {
              auto f = static_cast<File *>(p)->fp;
              return f && !std::fflush(f);
            }};
  }
};
} // namespace mm161
