#pragma once
#include "adapter.hpp"
#include <ff.h>

#include <diskio.h>

#if FF_LFN_UNICODE != 2 || FF_MAX_LFN != 255 || FF_LFN_BUF < 765 ||            \
    FF_FS_MINIMIZE != 0
#error "Use UTF-8 FatFs with 255 UTF-16 units, 765 UTF-8 bytes and stat enabled"
#endif

namespace r134 {
// Optional two-line read-only filter below FatFs. Invalidate BEFORE every
// removal, remount or write. Sector reads outside the FAT bypass both lines.
// Never call the public disk_read recursively. Use the underlying MSC driver.
template <unsigned Width = 4> struct FatWindow {
  static_assert(Width > 0 && Width <= 4 && FF_MAX_SS == 512 &&
                FF_MIN_SS == 512);
  LBA_t start{}, length{}, addr[2]{};
  unsigned recent{};
  alignas(4) BYTE bytes[2][Width * 512];
  void clear() { start = length = addr[0] = addr[1] = 0; }
  void bind(const FATFS &f) {
    clear();
    if (f.fs_type == FS_FAT16 && f.pdrv == 0) {
      start = f.fatbase;
      length = f.fsize;
    }
  }
  template <class Raw>
  DRESULT read(BYTE drive, BYTE *dst, LBA_t sector, UINT n, Raw raw) {
    if (!start || drive || n != 1 || sector < start || sector - start >= length)
      return raw(drive, dst, sector, n);
    LBA_t base = sector - (sector - start) % Width;
    if (addr[recent] != base) {
      recent ^= 1;
      if (addr[recent] != base) {
        addr[recent] = 0;
        unsigned count = std::min<unsigned>(Width, length - (base - start));
        DRESULT status = raw(drive, bytes[recent], base, count);
        if (status != RES_OK)
          return status;
        addr[recent] = base;
      }
    }
    memcpy(dst, bytes[recent] + (sector - base) * 512, 512);
    return RES_OK;
  }
};
// Single mounted drive, FF_FS_RPATH=0. Invalidate on removal and change
// epoch on every remount. The disk driver must pump during blocking calls.
struct Fat {
  FIL file{};
  FILINFO info{};
  char opened[Path]{};
  uint32_t epoch{};
  Stamp binding{};
  uint32_t openedEpoch{};
  bool validated{};
  bool (*poll)(uint32_t) = nullptr;
  void close() {
    if (*opened)
      f_close(&file);
    *opened = 0;
    validated = false;
  }
  IO io() { return {this, stat, read, alive, bound}; }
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
    if (v.epoch != v.openedEpoch || strcmp(path, v.opened)) {
      v.close();
      if (f_open(&v.file, path, FA_READ) != FR_OK)
        return false;
      strcpy(v.opened, path);
      v.openedEpoch = v.epoch;
    }
    UINT actual = 0;
    if (f_tell(&v.file) == off ||
        (f_lseek(&v.file, off) == FR_OK && f_tell(&v.file) == off))
      if (f_read(&v.file, dst, n, &actual) == FR_OK && actual == n &&
          v.epoch == v.openedEpoch)
        return true;
    v.close();
    return false;
  }
  // The drive is immutable until removal. Keep sequential refills to one
  // f_read, without walking a potentially huge directory before every page.
  static bool bound(void *ctx, const char *path, Stamp expected, uint32_t off,
                    uint8_t *dst, unsigned n) {
    auto &v = *static_cast<Fat *>(ctx);
    if (!v.validated || v.epoch != v.openedEpoch || strcmp(path, v.opened)) {
      Stamp actual;
      if (!stat(ctx, path, actual) || !(expected == actual))
        return false;
      if (!read(ctx, path, off, dst, n))
        return false;
      v.binding = actual;
      v.validated = true;
      return true;
    }
    return v.binding == expected && read(ctx, path, off, dst, n);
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
    memmove(path, folder, strlen(folder) + 1);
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
