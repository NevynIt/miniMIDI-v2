// Memory-only backend. No pass-through I/O. Removal, reset and error
// injection all operate on this one private copy of the test filesystem.
#include "ff.h"

#include "diskio.h"
#include "store.hpp"
#include <cstring>
using namespace r65;

namespace {
constexpr unsigned Sectors = 16384;
uint8_t media[Sectors * 512], scratch[65536];
FATFS fs;
bool present = false, cut = false;
unsigned writes = 0, syncs = 0, cutAt = 0, kept = 0, sealAt = 0, phase = 0;
uint32_t volume = 1, totalWrites = 0;
enum { Data = 1, BeforeSeal, TornSeal, LostAck, SecondFat };

bool store_sector(unsigned offset, const BYTE *block) {
  ++writes;
  ++totalWrites;
  const bool publishing =
      (!memcmp(block, "P651", 4) || !memcmp(block, "B651", 4)) &&
      !memcmp(block + 504, "DONE", 4);
  if (publishing && !sealAt)
    sealAt = writes;
  unsigned prefix = 513;
  if (cutAt && writes == cutAt)
    prefix = kept;
  if (phase == Data && !memcmp(block, "RIFF", 4) &&
      !memcmp(block + 8, "sfbk", 4))
    prefix = 193;
  if (phase == SecondFat && offset >= 33 * 512 && offset < 65 * 512 &&
      memcmp(media + offset, block, 512))
    prefix = 0;
  if (publishing && writes == sealAt && phase >= BeforeSeal && phase <= LostAck)
    prefix = phase == BeforeSeal ? 0 : phase == TornSeal ? 256 : 512;
  cut = prefix <= 512;
  memcpy(media + offset, block, cut ? prefix : 512);
  return !cut;
}

Result mount(bool startup) {
  f_mount(nullptr, "", 0);
  cut = false;
  if (!present || f_mount(&fs, "", 1) != FR_OK)
    return attach(0, startup);
  // This geometry belongs only to prepare.py. Never repair divergent FATs.
  const bool agree = !memcmp(media + 512, media + 33 * 512, 32 * 512);
  return attach(volume, startup, agree);
}

const char *status(Result r) {
  static const char *names[] = {"ok",      "missing",   "name",    "invalid",
                                "stale",   "new",       "replace", "confirm",
                                "failed",  "uncertain", "full",    "dirty",
                                "builtIn", "readOnly"};
  return names[static_cast<unsigned>(r)];
}
} // namespace

extern "C" DSTATUS disk_status(BYTE d) {
  return d || !present || cut ? STA_NOINIT : 0;
}
extern "C" DSTATUS disk_initialize(BYTE d) { return disk_status(d); }
extern "C" DRESULT disk_ioctl(BYTE d, BYTE cmd, void *) {
  if (disk_status(d) || cmd != CTRL_SYNC)
    return RES_ERROR;
  ++syncs;
  return RES_OK;
}
extern "C" DRESULT disk_read(BYTE d, BYTE *dest, LBA_t pos, UINT n) {
  if (disk_status(d) || pos >= Sectors || !n || n > Sectors - pos)
    return RES_ERROR;
  memcpy(dest, media + 512 * pos, 512 * n);
  return RES_OK;
}
extern "C" DRESULT disk_write(BYTE d, const BYTE *src, LBA_t pos, UINT n) {
  if (disk_status(d) || pos >= Sectors || !n || n > Sectors - pos)
    return RES_ERROR;
  for (unsigned i = 0; i < n; ++i)
    if (!store_sector((pos + i) * 512, src + i * 512))
      return RES_ERROR;
  return RES_OK;
}

extern "C" uint8_t *image() { return media; }
extern "C" uint8_t *buffer() { return scratch; }
extern "C" const char *label(int which) {
  if (which == -1)
    return session.boot.name;
  if (which == -2)
    return session.source.name;
  if (which == -3)
    return session.pending.name;
  if (which >= 0 && unsigned(which) < session.count)
    return session.entries[which].name;
  return "";
}
extern "C" unsigned field(unsigned k) {
  const auto &s = session;
  const unsigned info[] = {s.count,
                           s.mounted,
                           s.source.generation,
                           s.edit.level,
                           s.edit.first,
                           s.edit.monitor,
                           s.edit.record,
                           s.dirty,
                           s.playing,
                           s.armed,
                           s.boot.generation,
                           s.pending.generation,
                           writes,
                           syncs,
                           sealAt,
                           s.writable,
                           totalWrites};
  if (k < sizeof(info) / sizeof(*info))
    return info[k];
  if (k >= 20 && k - 20 < s.count)
    return s.entries[k - 20].generation;
  return 0;
}

extern "C" void inject(unsigned sector, unsigned prefix) {
  cutAt = sector;
  kept = prefix <= 512 ? prefix : 0;
}

// Native and WebAssembly use this same small test console. No script
// evaluation.
extern "C" const char *act(const char *op, const char *name, unsigned num) {
  if (!strcmp(op, "eject")) {
    detach();
    present = false;
    f_mount(nullptr, "", 0);
    return "missing";
  }
  if (!strcmp(op, "insert")) {
    present = true;
    volume = num;
    return status(mount(false));
  }
  if (!strcmp(op, "start")) {
    present = true;
    volume = num;
    return status(mount(true));
  }
  if (!strcmp(op, "restart"))
    return status(mount(true));
  if (!strcmp(op, "cancel")) {
    cancel();
    return "ok";
  }
  if (!strcmp(op, "load"))
    return status(load(name, num != 0));
  if (!strcmp(op, "preview"))
    return status(preview(name));
  if (!strcmp(op, "edit"))
    return status(edit({uint8_t(num), uint8_t(num >> 8), uint8_t(num >> 16),
                        uint8_t(num >> 24)}));
  if (!strcmp(op, "play")) {
    session.playing = true;
    return "ok";
  }
  if (!strcmp(op, "arm")) {
    session.armed = true;
    return "ok";
  }
  if (!strcmp(op, "stop")) {
    session.playing = session.armed = false;
    return "ok";
  }
  bool boot = !strcmp(op, "boot"), replace = !strcmp(op, "replace");
  if (!boot && !replace && strcmp(op, "save"))
    return "invalid";
  writes = syncs = sealAt = 0;
  phase = num;
  Result r = boot ? choose_boot(name) : confirm(replace);
  phase = cutAt = 0;
  // Lose all file handles on a fault. Preserve live edits on a running rig.
  if (cut || r == Result::Uncertain || r == Result::Failed || r == Result::Full)
    mount(false);
  return status(r);
}

// Export a member of the saved revision, never the dirty editor.
extern "C" int member(const char *path) {
  const auto &s = session.source;
  if (!session.mounted || session.sourceVolume != session.volume ||
      !s.generation || !path || strlen(path) > 48 || strstr(path, "..") ||
      strchr(path, ':'))
    return -1;
  char p[96] = "Sets/";
  strcat(p, s.name);
  strcat(p, s.side() == 'A' ? "/A/" : "/B/");
  strcat(p, path);
  FIL f;
  if (f_open(&f, p, FA_READ) != FR_OK)
    return -1;
  UINT size = f_size(&f), got = 0;
  bool ok = size <= sizeof scratch &&
            f_read(&f, scratch, size, &got) == FR_OK && size == got;
  return f_close(&f) == FR_OK && ok ? int(got) : -1;
}

#ifdef R65_SEED
// Test setup only. Never included in browser or target object builds.
extern "C" bool seed(const char *path, unsigned size) {
  if (!present) {
    present = true;
    if (f_mount(&fs, "", 1) != FR_OK)
      return false;
  }
  if (!*path)
    return provision();
  if (size > sizeof scratch)
    return false;
  if (size == 0)
    return f_mkdir(path) == FR_OK;
  FIL f;
  UINT done = 0;
  if (f_open(&f, path, FA_CREATE_NEW | FA_WRITE) != FR_OK)
    return false;
  bool ok = f_write(&f, scratch, size, &done) == FR_OK && done == size;
  return f_close(&f) == FR_OK && ok;
}
extern "C" bool fill() {
  FIL f;
  if (f_open(&f, "FILL.BIN", FA_CREATE_NEW | FA_WRITE) != FR_OK)
    return false;
  UINT n;
  do {
    if (f_write(&f, scratch, sizeof scratch, &n) != FR_OK)
      return false;
  } while (n == sizeof scratch);
  return f_close(&f) == FR_OK;
}
#endif
