// One pre-show transfer on the existing TinyUSB host, before music starts.
// Include once. A separate inventory owner must approve the exact session.
// Allocation is static. A timed-out transfer can only reach the quarantine buffer.
#pragma once
#include "tusb.h"
#include "ff.h"
#include "diskio.h"
#include "mmb1.hpp"
#include "expected.hpp"
#include <cstring>

namespace usb_bank {
static_assert(FF_FS_READONLY && FF_MIN_SS == 512 && FF_MAX_SS == 512 && !FF_USE_MKFS);
#ifdef HALO_ONLY
constexpr unsigned bytes = 11164, idCount = 1, crc = haloCRC;
constexpr char path[] = "miniMIDI/NIGHT8/HALO.BIN";
#else
constexpr unsigned bytes = 64648, idCount = 10, crc = 0xbf5ab681;
constexpr char path[] = "miniMIDI/NIGHT8/BANK.BIN";
#endif
enum class Result { absent, rejected, timeout, lost, io, index, size, corrupt, ready };
struct Boot {
  using Service = void (*)();
  using Clock = uint32_t (*)();
  alignas(4) uint8_t arena[bytes]{}, packet[2048]{};
  FATFS fs{};
  FIL file{};
  mmb1::Bank bank{};
  Service service{};
  Clock now{};
  uint32_t started{}, reads{}, sectors{}, capacity{}, longest{}, elapsed{};
  unsigned addr{};
  Result result = Result::absent;
  bool attempted{}, open{}, pending{}, valid{};

  // 2 s from selection, including mount and decode. The enclosing application
  // has a separate discovery deadline. Never call load from within tuh_task.
  bool within() {
    elapsed = now() - started;
    if (elapsed >= 2000 && open)
      fail(Result::timeout);
    return open;
  }
  void fail(Result reason) {
    open = false;
    pending = false;
    result = reason;
  }
  void detached(uint8_t a) {
    if (a == addr && open)
      fail(Result::lost);
  }
  static bool complete(uint8_t a, const tuh_msc_complete_data_t *x) {
    auto &b = *reinterpret_cast<Boot *>(x->user_arg);
    if (!b.open || !b.pending || b.addr != a)
      return false;
    b.valid = x->scsi_data == b.packet && x->csw->signature == MSC_CSW_SIGNATURE &&
              x->cbw->tag == x->csw->tag && !x->csw->data_residue && !x->csw->status;
    b.pending = false;
    return true;
  }
  bool read(BYTE *dst, LBA_t pos, UINT n) {
    if (!n || n > 4 || pos >= capacity || n > capacity - pos || reads >= 192 || !within())
      return false;
    const auto start = now();
    ++reads;
    valid = false;
    pending = true;
    memset(packet, 0, sizeof packet);
    if (!tuh_msc_read10(addr, 0, packet, pos, n, complete, reinterpret_cast<uintptr_t>(this))) {
      fail(Result::io);
      return false;
    }
    while (pending && within()) {
      service();
      if (open && now() - start >= 250)
        fail(Result::timeout);
    }
    const uint32_t delay = now() - start;
    if (delay > longest)
      longest = delay;
    if (!within())
      return false;
    if (!valid) {
      fail(Result::io);
      return false;
    }
    memcpy(dst, packet, 512 * n);
    sectors += n;
    return true;
  }
  bool fetch(const char *name, uint8_t *dst, unsigned size, Result bad) {
    if (f_open(&file, name, FA_READ) != FR_OK) {
      if (open)
        fail(bad);
      return false;
    }
    bool ok = f_size(&file) == size;
    for (unsigned i = 0; ok && i < size; i += 2048) {
      const unsigned n = size - i < 2048 ? size - i : 2048;
      UINT got = 0;
      ok = within() && f_read(&file, dst + i, n, &got) == FR_OK && got == n;
      if (!ok && open)
        fail(Result::io);
    }
    if (f_close(&file) != FR_OK)
      ok = false;
    if (!ok && open)
      fail(bad);
    return ok;
  }
  bool check() {
    uint8_t text[sizeof(indexText) - 1];
    if (!fetch("miniMIDI/NIGHT8/INDEX.TXT", text, sizeof text, Result::index))
      return false;
    if (memcmp(text, indexText, sizeof text)) {
      fail(Result::index);
      return false;
    }
    if (!fetch(path, arena, bytes, Result::size))
      return false;
    mmb1::Bank candidate{};
    if (!within())
      return false;
    if (mmb1::le16(arena + 6) != idCount ||
        mmb1::decode(arena, bytes, candidate) != mmb1::Error::ok || !candidate.find(mmb1::halo) ||
        candidate.sounds[9].root != 72 || candidate.sounds[9].frames != 5568 ||
        mmb1::crc32(arena, bytes) != crc) {
      fail(Result::corrupt);
      return false;
    }
    service();
    if (!within())
      return false;
    bank = candidate;
    return true;
  }
  const mmb1::Bank *published() const { return result == Result::ready ? &bank : nullptr; }
  const mmb1::Bank *load(uint8_t approved, Service poll, Clock millis) {
    if (attempted)
      return published();
    attempted = true;
    if (!approved || approved > CFG_TUH_DEVICE_MAX || !tuh_msc_mounted(approved))
      return nullptr;
    result = Result::rejected;
    if (tuh_msc_get_maxlun(approved) != 1 || tuh_msc_get_block_size(approved, 0) != 512)
      return nullptr;
    capacity = tuh_msc_get_block_count(approved, 0);
    if (!capacity)
      return nullptr;
    service = poll;
    now = millis;
    started = now();
    addr = approved;
    open = true;
    result = Result::io;
    bool ok = f_mount(&fs, "", 1) == FR_OK && check();
    if (f_mount(nullptr, "", 0) != FR_OK)
      ok = false;
    if (within() && ok)
      result = Result::ready;
    open = false;
    return published();
  }
};
static Boot boot;
} // namespace usb_bank
extern "C" DSTATUS disk_status(BYTE d) {
  return !d && usb_bank::boot.open ? STA_PROTECT : STA_NOINIT;
}
extern "C" DSTATUS disk_initialize(BYTE d) { return disk_status(d); }
extern "C" DRESULT disk_read(BYTE d, BYTE *p, LBA_t l, UINT n) {
  return !d && usb_bank::boot.read(p, l, n) ? RES_OK : RES_ERROR;
}
extern "C" DRESULT disk_ioctl(BYTE, BYTE, void *) { return RES_PARERR; }
extern "C" void tuh_msc_umount_cb(uint8_t addr) { usb_bank::boot.detached(addr); }

// This rehearsal accepts the invented fixture on the model hub only. It
// cannot select an arbitrary real stick. Supply live inventory separately.
namespace usb_bank {
inline uint8_t fixtureAddress() {
  uint8_t selected = 0;
  for (uint8_t a = 1; a <= CFG_TUH_DEVICE_MAX; ++a) {
    if (!tuh_mounted(a) || !tuh_msc_mounted(a))
      continue;
    tuh_bus_info_t path{};
    uint16_t vid, pid;
    if (selected || !tuh_bus_info_get(a, &path) || path.rhport != 1 || !path.hub_addr ||
        path.hub_port != 4 || !tuh_vid_pid_get(path.hub_addr, &vid, &pid) || vid != 0x2109 ||
        pid != 0x2822 || !tuh_vid_pid_get(a, &vid, &pid) || vid != 0xf00d || pid != 0x103b)
      return 0;
    selected = a;
  }
  return selected;
}
} // namespace usb_bank
