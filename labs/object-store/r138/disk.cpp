#include "storage.hpp"
using namespace files;
extern "C" DSTATUS disk_status(BYTE d) {
  return d || !active || !active->valid(active->epoch) ? STA_NOINIT
         : active->writing                             ? 0
                                                       : STA_PROTECT;
}
extern "C" DSTATUS disk_initialize(BYTE d) { return disk_status(d); }
template <class Fn>
static DRESULT call(BYTE d, bool save, LBA_t pos, UINT n, Fn fn) {
  if (d || !active || !active->valid(active->epoch))
    return RES_NOTRDY;
  auto &v = *active;
  auto &a = *v.dev;
  if (save && (!v.writing || !a.writable()))
    return RES_WRPRT;
  if (!n || pos >= a.capacity || n > a.capacity - pos)
    return RES_PARERR;
  auto t = a.us();
  bool ok = a.poll() && fn(a) && a.poll() && v.valid(v.epoch);
  a.driverUs += a.us() - t;
  if (!ok) {
    v.failed = true;
    return RES_ERROR;
  }
  return RES_OK;
}
extern "C" DRESULT disk_read(BYTE d, BYTE *p, LBA_t l, UINT n) {
  return call(d, false, l, n, [&](Device &a) {
    ++a.reads;
    return a.get(l, p, n);
  });
}
#if !FF_FS_READONLY
extern "C" DRESULT disk_write(BYTE d, const BYTE *p, LBA_t l, UINT n) {
  return call(d, true, l, n, [&](Device &a) {
    ++a.writes;
    return a.put(l, p, n);
  });
}
#endif
extern "C" DRESULT disk_ioctl(BYTE d, BYTE cmd, void *) {
  if (cmd != CTRL_SYNC)
    return RES_PARERR;
  return call(d, true, 0, 1, [](Device &a) {
    ++a.flushes;
    return a.flush();
  });
}
