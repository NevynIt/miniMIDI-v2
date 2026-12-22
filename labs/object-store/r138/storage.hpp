#pragma once
// One foreground owner and one selected volume. Never poll from inside an
// audio callback. No direct file pointers escape into the sampler.
#include "fatfs.hpp"
#include "fixture.hpp"
#include <cstdio>
namespace files {
static_assert(FF_MIN_SS == 512 && FF_MAX_SS == 512 && FF_FS_TINY &&
              FF_VOLUMES == 1 && !FF_FS_RPATH && !FF_USE_MKFS && !FF_USE_TRIM);
enum class Error : unsigned {
  ok,
  absent,
  changed,
  cancelled,
  busy,
  path,
  missing,
  exists,
  full,
  protect,
  range,
  io,
  invalid
};
struct Device {
  // start checks the actual medium. Session must change on detach, failure
  // and remount. A sector transfer must finish fully or return false.
  virtual bool start() = 0;
  virtual void stop() = 0;
  virtual uint32_t session() = 0;
  virtual bool get(uint32_t sector, uint8_t *p, unsigned count) = 0;
  virtual bool put(uint32_t, const uint8_t *, unsigned) { return false; }
  virtual bool flush() { return false; }
  virtual bool writable() { return false; }
  virtual uint32_t us() = 0;
  virtual bool pump() = 0;
  uint32_t capacity{}, driverUs{}, reads{}, writes{}, flushes{};
  void (*during)(void *){};
  void *load{};
  bool cancelled{};
  bool poll() {
    if (!pump())
      cancelled = true;
    if (during)
      during(load);
    return !cancelled;
  }
};
struct File {
  FIL h{};
  uint32_t epoch{};
  bool saving{};
  File() = default;
  File(const File &) = delete;
  File &operator=(const File &) = delete;
  unsigned size() const { return f_size(&h); }
  unsigned position() const { return f_tell(&h); }
};
struct Browser {
  r134::Walker walk{};
  uint32_t epoch{};
  Browser() = default;
  Browser(const Browser &) = delete;
  Browser &operator=(const Browser &) = delete;
};
struct Store;
inline Store *active{};
inline uint32_t nextEpoch{};
struct Store {
  FATFS fs{};
  FILINFO info{};
  Device *dev{};
  uint32_t epoch{}, media{};
  unsigned handles{};
  bool writing{}, failed{}, created{};
  Error err{};
  Store() = default;
  Store(const Store &) = delete;
  Store &operator=(const Store &) = delete;
  bool fail(Error e) {
    err = e;
    return false;
  }
  bool ok() {
    err = Error::ok;
    return true;
  }
  bool valid(uint32_t ticket) {
    if (!dev || active != this || !epoch || ticket != epoch)
      return fail(Error::changed);
    if (dev->cancelled)
      return fail(Error::cancelled);
    if (failed)
      return fail(Error::io);
    if (!media || dev->session() != media) {
      failed = true;
      return fail(Error::changed);
    }
    return true;
  }
  bool done(FRESULT e) {
    if (!valid(epoch))
      return false;
    switch (e) {
    case FR_OK:
      return ok();
    case FR_NO_FILE:
    case FR_NO_PATH:
      return fail(Error::missing);
    case FR_INVALID_NAME:
      return fail(Error::path);
    case FR_EXIST:
      return fail(Error::exists);
    case FR_WRITE_PROTECTED:
      return fail(Error::protect);
    case FR_DENIED:
      return fail(Error::full);
    default:
      return fail(Error::io);
    }
  }
  // The caller starts its selected provider once, then remounts explicitly.
  bool mount(Device &provider, bool save = false) {
    if (active || dev)
      return fail(Error::busy);
    if (!provider.session() || !provider.capacity)
      return fail(Error::absent);
    if (save && !provider.writable())
      return fail(Error::protect);
    if (nextEpoch == UINT32_MAX)
      return fail(Error::changed);
    media = provider.session();
    dev = &provider;
    active = this;
    epoch = ++nextEpoch;
    writing = save;
    failed = created = false;
    handles = 0;
    if (!done(f_mount(&fs, "", 1))) {
      detach();
      return false;
    }
    return true;
  }
  // No implicit sync. Invalidate all open handles, even if the driver was
  // replaced by the same medium. Explicit sync + close precede a clean detach.
  void detach() {
    if (active == this) {
      f_mount(nullptr, "", 0);
      active = nullptr;
    }
    epoch = media = handles = 0;
    dev = nullptr;
    writing = created = false;
  }
  bool safe(const char *path) {
    if (!r134::validPath(path))
      return fail(Error::path);
    return true;
  }
  bool stat(const char *path, r134::Stamp &s) {
    if (!valid(epoch) || !safe(path) || !done(f_stat(path, &info)))
      return false;
    if (info.fattrib & AM_DIR)
      return fail(Error::invalid);
    s = {uint32_t(info.fsize), epoch};
    return ok();
  }
  bool browse(Browser &b, const char *folder = "") {
    if (!valid(epoch))
      return false;
    if (b.epoch == epoch || writing)
      return fail(Error::busy);
    if (!folder || (*folder && !safe(folder)))
      return fail(Error::path);
    b.walk.depth = 0;
    if (!b.walk.begin(folder))
      return done(b.walk.result);
    b.epoch = epoch;
    ++handles;
    return ok();
  }
  // Each call is one folder step. The path is borrowed until next().
  bool next(Browser &b, r134::Event &event, bool recursive = false) {
    if (!valid(b.epoch))
      return false;
    event = b.walk.step(recursive);
    if (event == r134::Event::error)
      return done(b.walk.result);
    return valid(b.epoch) && ok();
  }
  bool close(Browser &b) {
    if (!valid(b.epoch))
      return false;
    b.walk.close();
    b.epoch = 0;
    --handles;
    return ok();
  }
  bool open(File &f, const char *path) {
    if (!valid(epoch) || !safe(path))
      return false;
    if (writing || f.epoch == epoch)
      return fail(Error::busy);
    if (!done(f_open(&f.h, path, FA_READ)))
      return false;
    f.epoch = epoch;
    f.saving = false;
    ++handles;
    return ok();
  }
  bool seek(File &f, uint32_t pos) {
    if (!valid(f.epoch))
      return false;
    if (f.saving || pos > f.size())
      return fail(Error::range);
    if (f.position() == pos)
      return ok();
    if (!done(f_lseek(&f.h, pos)))
      return false;
    return f.position() == pos || fail(Error::io);
  }
  bool read(File &f, uint8_t *out, unsigned n, unsigned &got) {
    got = 0;
    if (!valid(f.epoch))
      return false;
    if (f.saving || (!out && n))
      return fail(Error::invalid);
    if (!n)
      return ok();
    unsigned expected = std::min(n, f.size() - f.position());
    UINT count = 0;
    if (!done(f_read(&f.h, out, n, &count)))
      return false;
    if (count != expected)
      return fail(Error::io);
    got = count;
    return ok();
  }
  bool at(File &f, unsigned pos, uint8_t *out, unsigned n) {
    unsigned got = 0;
    if (!seek(f, pos) || !read(f, out, n, got))
      return false;
    return got == n || fail(Error::range);
  }
  bool close(File &f) {
    if (!valid(f.epoch))
      return false;
    if (!done(f_close(&f.h)))
      return false;
    f.epoch = 0;
    --handles;
    return ok();
  }
#if !FF_FS_READONLY
  // The write session cannot see open readers. Only create-new saves in
  // the freshly acquired namespace are supported, never edits or renames.
  bool newFolder() {
    if (!valid(epoch))
      return false;
    if (!writing || handles || created)
      return fail(Error::protect);
    if (!done(f_mkdir(tide::dir)))
      return false;
    created = true;
    return ok();
  }
  bool create(File &f, const char *path) {
    if (!valid(epoch) || !safe(path))
      return false;
    if (!writing || !created || handles || !dev->writable())
      return fail(Error::protect);
    if (strcmp(path, tide::wave) && strcmp(path, tide::patch))
      return fail(Error::path);
    if (!done(f_open(&f.h, path, FA_WRITE | FA_CREATE_NEW)))
      return false;
    ++handles;
    f.epoch = epoch;
    f.saving = true;
    return ok();
  }
  bool write(File &f, const uint8_t *p, unsigned n, unsigned &sent) {
    sent = 0;
    if (!valid(f.epoch))
      return false;
    if (!writing || !f.saving || !p || !n)
      return fail(Error::protect);
    if (!done(f_write(&f.h, p, n, &sent)))
      return false;
    return sent == n || fail(Error::full);
  }
  bool sync(File &f) {
    if (!valid(f.epoch))
      return false;
    return (writing && f.saving) ? done(f_sync(&f.h)) : fail(Error::protect);
  }
#endif
};
struct Sampler {
  Store *v{};
  uint32_t epoch{};
  File file{};
  char path[r134::Path]{};
  r134::Stamp stamp{};
  bool (*wanted)(uint32_t){};
  bool bind(Store &store, bool (*live)(uint32_t) = nullptr) {
    if (!store.valid(store.epoch) || store.writing)
      return false;
    if (v && file.epoch == epoch && v->epoch == epoch && !v->close(file))
      return false;
    file.epoch = 0;
    v = &store;
    epoch = v->epoch;
    path[0] = 0;
    wanted = live;
    return true;
  }
  bool close() {
    bool ok = !v || !file.epoch || v->close(file);
    v = nullptr;
    epoch = 0;
    return ok;
  }
  bool current() { return v && v->valid(epoch); }
  static bool alive(void *p, uint32_t id) {
    auto &a = *static_cast<Sampler *>(p);
    return a.current() && a.v->dev->poll() && a.current() &&
           (!a.wanted || a.wanted(id));
  }
  static bool stat(void *p, const char *s, r134::Stamp &x) {
    auto &a = *static_cast<Sampler *>(p);
    return a.current() && a.v->stat(s, x);
  }
  bool pull(const char *s, const r134::Stamp *expected, unsigned off,
            uint8_t *dst, unsigned n) {
    if (!current() || !r134::validPath(s) || !dst || !n || n > r134::Chunk)
      return false;
    if (file.epoch != epoch || strcmp(path, s)) {
      if (file.epoch == epoch && !v->close(file))
        return false;
      path[0] = 0;
      if (!v->stat(s, stamp) || (expected && !(stamp == *expected)) ||
          !v->open(file, s))
        return false;
      strcpy(path, s);
    }
    return (!expected || *expected == stamp) && off <= stamp.size &&
           n <= stamp.size - off && v->at(file, off, dst, n);
  }
  static bool read(void *p, const char *s, uint32_t off, uint8_t *d,
                   unsigned n) {
    return static_cast<Sampler *>(p)->pull(s, nullptr, off, d, n);
  }
  static bool bound(void *p, const char *s, r134::Stamp x, uint32_t off,
                    uint8_t *d, unsigned n) {
    return static_cast<Sampler *>(p)->pull(s, &x, off, d, n);
  }
  r134::IO io() { return {this, stat, read, alive, bound}; }
};
} // namespace files
