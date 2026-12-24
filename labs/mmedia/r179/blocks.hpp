#pragma once
#include "medium.hpp"
namespace mm179 {
// Relative LBAs within the preallocated file. Host owns filesystem translation,
// device identity, bounded timeout, transfer completion and eject arbitration.
struct Blocks {
  void *context;
  U (*epoch)(void *);
  // For writes the transfer buffer is borrowed read-only, even for DMA.
  bool (*transfer)(void *, bool write, U lba, unsigned blocks, B *data);
  bool (*barrier)(void *);
  U opened{};
  alignas(4) B bounce[512]{};
  bool live() { return opened && opened == epoch(context); }
  bool access(U off, B *out, const B *in, U n) {
    if (off > Medium::limit || n > Medium::limit - off)
      return false;
    while (n) {
      U lba = off / 512, skip = off % 512, k = 512 - skip;
      if (k > n)
        k = n;
      if (!live())
        return false;
      if (!skip && n >= 512 && !(uintptr_t(out ? out : in) & 3)) {
        k = (n > 2048 ? 2048 : n) / 512 * 512;
        if (!transfer(context, !out, lba, k / 512,
                      out ? out : const_cast<B *>(in)))
          return false;
      } else {
        if ((out || k != 512) && !transfer(context, false, lba, 1, bounce))
          return false;
        if (out)
          memcpy(out, bounce + skip, k);
        else {
          memcpy(bounce + skip, in, k);
          if (!live() || !transfer(context, true, lba, 1, bounce))
            return false;
        }
      }
      if (!live())
        return false;
      off += k;
      n -= k;
      if (out)
        out += k;
      else
        in += k;
    }
    return true;
  }
  IO file(U size) {
    opened = epoch(context);
    return {this,
            size,
            opened,
            [](void *p) {
              auto &b = *static_cast<Blocks *>(p);
              return b.epoch(b.context);
            },
            [](void *p, U off, B *b, unsigned n) {
              return static_cast<Blocks *>(p)->access(off, b, nullptr, n);
            },
            [](void *p, U off, const B *b, unsigned n) {
              return static_cast<Blocks *>(p)->access(off, nullptr, b, n);
            },
            [](void *p) {
              auto &b = *static_cast<Blocks *>(p);
              return b.live() && b.barrier && b.barrier(b.context) && b.live();
            }};
  }
};
// USB MSC transport wrapper. submit must wait for matching successful CSW,
// check residue, and reject replaced devices. Commands address file-relative
// sectors for a virtual LUN or a verified, contiguous extent.
struct MSC {
  void *ctx;
  U first;
  bool (*submit)(void *, const B *cdb10, B *, unsigned);
  static bool transfer(void *p, bool write, U lba, unsigned count, B *b) {
    auto &m = *static_cast<MSC *>(p);
    if (!count || count > 4 || lba >= Medium::limit / 512 ||
        count > Medium::limit / 512 - lba ||
        m.first > UINT32_MAX - lba - (count - 1))
      return false;
    U a = m.first + lba;
    B c[10] = {B(write ? 0x2a : 0x28),
               0,
               B(a >> 24),
               B(a >> 16),
               B(a >> 8),
               B(a),
               0,
               0,
               B(count),
               0};
    return m.submit(m.ctx, c, b, count * 512);
  }
  static bool sync(void *p) {
    auto &m = *static_cast<MSC *>(p);
    B c[10] = {0x35};
    return m.submit(m.ctx, c, nullptr, 0);
  }
};
} // namespace mm179
