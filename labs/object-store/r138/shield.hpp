#pragma once
#include "storage.hpp"
namespace files {
inline unsigned u16(const uint8_t *p) { return p[0] | unsigned(p[1]) << 8; }
inline unsigned u32(const uint8_t *p) { return u16(p) | u16(p + 2) << 16; }
// Add only one root slot, fresh FAT links and the corresponding data clusters.
// The provider also verifies the physical medium. This is not a filesystem
// repair.
struct Shield {
  alignas(4) uint8_t a[4096], b[4096];
  unsigned fat{}, length{}, entryBytes{}, data{}, csize{}, root{}, slot{},
      free{}, need{}, first{}, total{}, fsi{}, hint{}, volid{}, flags{};
  bool added{}, allow{}, clean{};
  Device *owner{};
  unsigned session{};
  bool fresh(unsigned c) const {
    return first && c >= first && c - first < need;
  }
  bool audit(Store &v, bool staging) {
    owner = nullptr;
    clean = allow = added = false;
    first = free = root = slot = fsi = hint = 0;
    if (!v.valid(v.epoch) || v.writing || v.handles)
      return false;
    auto &f = v.fs;
    auto &d = *v.dev;
    bool wide = f.fs_type == FS_FAT32;
    if ((!wide && f.fs_type != FS_FAT16) || f.n_fats != 2 || !f.csize)
      return false;
    entryBytes = wide ? 4 : 2;
    fat = f.fatbase;
    length = f.fsize;
    data = f.database;
    csize = f.csize;
    total = f.n_fatent;
    if (!f.volbase || fat < f.volbase || !length ||
        uint64_t(data) + uint64_t(total - 2) * csize > d.capacity ||
        uint64_t(length) * 512 < total * entryBytes ||
        uint64_t(fat) + 2ull * length > data)
      return false;
    auto get = [&](uint32_t l, uint8_t *p, unsigned n = 1) {
      return d.poll() && v.valid(v.epoch) && l < d.capacity &&
             n <= d.capacity - l && d.get(l, p, n) && v.valid(v.epoch);
    };
    if (!get(0, a) || !get(0, b) || memcmp(a, b, 512) ||
        u16(a + 510) != 0xaa55 || u32(a + 454) != f.volbase)
      return false;
    auto partition = u32(a + 458);
    if (!partition || partition > d.capacity - f.volbase ||
        !get(f.volbase, a) || u16(a + 510) != 0xaa55 || u16(a + 11) != 512)
      return false;
    unsigned volume = u16(a + 19) ? u16(a + 19) : u32(a + 32);
    if (volume > partition || uint64_t(data) + uint64_t(total - 2) * csize >
                                  uint64_t(f.volbase) + volume)
      return false;
    volid = u32(a + (wide ? 67 : 39));
    if (wide) {
      if (f.dirbase != 2 || u16(a + 40) & 0x80 || u16(a + 48) != 1)
        return false;
      fsi = f.volbase + 1;
      if (!get(fsi, a) || u32(a) != 0x41615252 || u32(a + 484) != 0x61417272 ||
          u32(a + 508) != 0xaa550000)
        return false;
      hint = u32(a + 488);
    }
    need = 2 + (tide::bytes + 512 * csize - 1) /
                   (512 * csize); // folder, small preset, sample
    unsigned run = 0;
    for (unsigned i = 0; i < length; i += 8) {
      auto n = std::min(8u, length - i);
      if (!get(fat + i, a, n) || !get(fat + length + i, b, n) ||
          memcmp(a, b, 512 * n))
        return false;
      for (unsigned j = 0; j < 512 * n; j += entryBytes) {
        unsigned c = (i * 512 + j) / entryBytes;
        if (c >= total)
          break;
        unsigned raw = wide ? u32(a + j) : u16(a + j),
                 value = wide ? raw & 0xfffffff : raw;
        if (!c) {
          if (value != (wide ? 0xffffff8u : 0xfff8u))
            return false;
          continue;
        }
        if (c == 1) {
          flags = value;
          if (flags != (wide ? 0xfffffffu : 0xffffu))
            return false;
          continue;
        }
        if (!value) {
          ++free;
          if (raw)
            run = 0;
          else if (++run >= need && !first)
            first = c + 1 - need;
        } else {
          run = 0;
          if (value == 1 ||
              (value >= total && value < (wide ? 0xffffff8u : 0xfff8u)))
            return false;
        }
        if (wide && c == 2 && !value)
          return false;
      }
    }
    clean = true;
    if (!staging)
      return true;
    if (!first || free < need + 64 || first < 2 || tide::small > 512 * csize)
      return false;
    if (f_stat(tide::dir, &v.info) != FR_NO_FILE || !v.valid(v.epoch))
      return false;
    const auto base = wide ? data : unsigned(f.dirbase);
    for (unsigned i = 0;
         i < (wide ? csize : unsigned(f.n_rootdir) / 16) && !root; i++) {
      if (!get(base + i, a))
        return false;
      for (unsigned j = 0; j < 512; j += 32)
        if (!a[j] || a[j] == 0xe5) {
          root = base + i;
          slot = j;
          break;
        }
    }
    owner = v.dev;
    session = v.media;
    return root != 0;
  }
#if !FF_FS_READONLY
  // The preflight must cover the selected immutable session. No intervening
  // provider change, remount via a different device, or parallel access.
  bool reserve(Store &v) {
    if (!v.valid(v.epoch) || v.dev != owner || session != v.media ||
        !v.writing || !root || !first || !clean || allow || added ||
        v.fs.fatbase != fat || v.fs.database != data || v.fs.n_fatent != total)
      return false;
    v.fs.last_clst = first - 1;
    v.fs.free_clst = free;
    allow = true;
    return true;
  }
  bool permitted(Device &d, unsigned l, const uint8_t *src, unsigned n) {
    if (!allow || !n || l >= d.capacity || n > d.capacity - l)
      return false;
    if (l >= data && l != root) {
      return fresh(2 + (l - data) / csize) &&
             fresh(2 + (l - data + n - 1) / csize);
    }
    if (n != 1 || !d.get(l, a, 1))
      return false;
    if (l == root) {
      if (added || (a[slot] && a[slot] != 0xe5) ||
          memcmp(src + slot, tide::dir, 8) ||
          memcmp(src + slot + 8, "   ", 3) || src[slot + 11] != AM_DIR ||
          ((u16(src + slot + 20) << 16) | u16(src + slot + 26)) != first ||
          memcmp(a, src, slot) ||
          memcmp(a + slot + 32, src + slot + 32, 480 - slot))
        return false;
      added = true;
      return true;
    }
    if (fsi && l == fsi) {
      auto left = u32(src + 488);
      return !memcmp(src, a, 488) && !memcmp(src + 496, a + 496, 16) &&
             left <= free && left >= free - need && fresh(u32(src + 492));
    }
    if (l < fat || l - fat >= length * 2)
      return false;
    auto start = ((l - fat) % length) * 512 / entryBytes;
    for (unsigned i = 0; i < 512; i += entryBytes) {
      if (!memcmp(a + i, src + i, entryBytes))
        continue;
      auto c = start + i / entryBytes;
      unsigned next = entryBytes == 4 ? u32(src + i) : u16(src + i);
      if (!fresh(c) || (next != (entryBytes == 4 ? 0xfffffffu : 0xffffu) &&
                        (!fresh(next) || next != c + 1)))
        return false;
    }
    return true;
  }
#endif
};
} // namespace files
