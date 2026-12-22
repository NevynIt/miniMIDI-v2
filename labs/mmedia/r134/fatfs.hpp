#pragma once
#include "adapter.hpp"
#include <ff.h>

#if FF_LFN_UNICODE != 2 || FF_MAX_LFN != 255 || FF_LFN_BUF < 765 ||            \
    FF_FS_MINIMIZE != 0
#error "Use UTF-8 FatFs with 255 UTF-16 units, 765 UTF-8 bytes and stat enabled"
#endif

namespace r134 {
// Single mounted drive, FF_FS_RPATH=0. Invalidate on removal and change
// epoch on every remount. The disk driver must pump during blocking calls.
struct Fat {
  FIL file{};
  FILINFO info{};
  char opened[Path]{};
  uint32_t epoch{};
  bool (*poll)(uint32_t) = nullptr;
  void close() {
    if (*opened)
      f_close(&file);
    *opened = 0;
  }
  IO io() { return {this, stat, read, alive}; }
  static bool alive(void *ctx, uint32_t id) {
    auto &v = *static_cast<Fat *>(ctx);
    return !v.poll || v.poll(id);
  }
  static bool stat(void *ctx, const char *path, Stamp &s) {
    auto &v = *static_cast<Fat *>(ctx);
    auto &f = v.info;
    if (!validPath(path) || f_stat(path, &f) != FR_OK || (f.fattrib & AM_DIR))
      return false;
#if FF_FS_EXFAT
    if (f.fsize > UINT32_MAX)
      return false;
#endif
    s = {uint32_t(f.fsize), ((uint32_t(f.fdate) << 16) | f.ftime) ^ v.epoch};
    return true;
  }
  static bool read(void *ctx, const char *path, uint32_t off, uint8_t *dst,
                   unsigned n) {
    auto &v = *static_cast<Fat *>(ctx);
    if (!validPath(path) || !n || n > Chunk)
      return false;
    if (strcmp(path, v.opened)) {
      v.close();
      if (f_open(&v.file, path, FA_READ) != FR_OK)
        return false;
      strcpy(v.opened, path);
    }
    UINT actual = 0;
    if (f_tell(&v.file) == off ||
        (f_lseek(&v.file, off) == FR_OK && f_tell(&v.file) == off))
      if (f_read(&v.file, dst, n, &actual) == FR_OK && actual == n)
        return true;
    v.close();
    return false;
  }
};
enum class Event : uint8_t {
  folder,
  sf2,
  dspreset,
  other,
  up,
  end,
  skipped,
  error
};
// One directory entry per step. Copy path before advancing. step(false)
// pages just one folder, step(true) walks the tree depth first.
struct Walker {
  static constexpr unsigned Depth = 16;
  DIR stack[Depth]{};
  FILINFO entry{};
  char path[Path]{};
  unsigned base[Depth]{}, depth{}, seen{}, skipped{};
  FRESULT result{};
  bool complete{};
  void close() {
    while (depth)
      f_closedir(&stack[--depth]);
  }
  bool begin(const char *folder = "") {
    close();
    complete = false;
    seen = skipped = 0;
    if (!folder || (*folder && !validPath(folder))) {
      result = FR_INVALID_NAME;
      return false;
    }
    strcpy(path, folder);
    result = f_opendir(stack, *path ? path : "/");
    if (result != FR_OK)
      return false;
    base[0] = strlen(path);
    depth = 1;
    return true;
  }
  Event step(bool descend = true) {
    if (!depth)
      return complete ? Event::end : Event::error;
    unsigned n = base[depth - 1];
    path[n] = 0;
    result = f_readdir(&stack[depth - 1], &entry);
    if (result != FR_OK) {
      close();
      return Event::error;
    }
    if (!*entry.fname) {
      result = f_closedir(&stack[--depth]);
      if (result != FR_OK) {
        close();
        return Event::error;
      }
      if (depth)
        return Event::up;
      complete = true;
      return Event::end;
    }
    ++seen;
    size_t k = strlen(entry.fname);
    if (n + !!n + k >= Path || strchr(entry.fname, '/') ||
        !validPath(entry.fname)) {
      ++skipped;
      return Event::skipped;
    }
    if (n)
      path[n++] = '/';
    strcpy(path + n, entry.fname);
    if (entry.fattrib & AM_DIR) {
      if (descend) {
        if (depth == Depth ||
            (result = f_opendir(&stack[depth], path)) != FR_OK) {
          ++skipped;
          return Event::skipped;
        }
        base[depth++] = n + k;
      }
      return Event::folder;
    }
    if (suffix(path, ".sf2"))
      return Event::sf2;
    if (suffix(path, ".dspreset"))
      return Event::dspreset;
    return Event::other;
  }
};
} // namespace r134
