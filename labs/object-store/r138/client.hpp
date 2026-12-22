#pragma once
#include "shield.hpp"
namespace files {
constexpr uint32_t expectedCRC[] = {0x1a6932fc, 0xccd86ae6, 0x6fa418a6,
                                    0x6fa418a6, 0x27bcc2cd, 0x0687ba86,
                                    0x3dd9c870, 0x3dd9c870};
constexpr unsigned repetitions = 2;
// On-board microseconds. The collector drains completed batches afterwards.
struct Row {
  const char *op;
  unsigned offset, requested, bytes, us, driver, span, gap, blocks, missed,
      error;
};
struct Meter {
  Device *dev{};
  bool loaded{};
  unsigned last{}, next{}, gap{}, blocks{}, missed{}, peak{}, phase{};
  volatile uint32_t mix{};
  static void service(void *p) { static_cast<Meter *>(p)->tick(); }
  void tick() {
    unsigned now = dev->us();
    gap = std::max(gap, now - last);
    last = now;
    if (!loaded || int32_t(now - next) < 0)
      return;
    unsigned skip = (now - next) / 1000;
    missed += skip;
    next += (skip + 1) * 1000;
    // A stopped USB MIDI port, with a matched 1 ms foreground render job.
    // Drop older late jobs. A block that completes past its deadline is late.
    unsigned hash = mix;
    for (unsigned j = 0; j < 48; j++) {
      int a =
          tide::tri(phase) + tide::tri(phase * 3 / 2) + tide::tri(phase * 2);
      phase += 23409859u;
      hash = hash * 33 + unsigned(a);
    }
    mix = hash;
    ++blocks;
    unsigned done = dev->us();
    peak = std::max(peak, done - now);
    if (int32_t(done - next) > 0)
      ++missed;
  }
  void start(Device &d, bool load) {
    *this = {};
    dev = &d;
    loaded = load;
    last = next = d.us();
    d.load = this;
    d.during = service;
  }
  void stop() {
    dev->during = nullptr;
    dev->load = nullptr;
  }
};
struct Client {
  static constexpr unsigned maxRows = 288;
  Store v;
  Browser browser;
  File f[4];
  Meter meter;
  alignas(4) uint8_t buf[tide::burst], ref[tide::burst];
  Row rows[maxRows];
  unsigned count{}, digest{}, actual{}, bad{};
  Device *dev{};
  unsigned lastEnd{};
  template <class Fn>
  bool time(const char *op, unsigned pos, unsigned request, Fn task) {
    if (count >= maxRows)
      return false;
    auto &d = *dev;

    actual = 0;
    auto du = d.driverUs;
    unsigned before = d.us();
    bool pass = d.poll() && task() && d.poll();
    auto end = d.us(), dt = end - before;
    rows[count++] = {op,
                     pos,
                     request,
                     actual,
                     dt,
                     d.driverUs - du,
                     end - lastEnd,
                     meter.gap,
                     meter.blocks,
                     meter.missed,
                     pass ? 0u : std::max(1u, unsigned(v.err))};
    lastEnd = end;
    meter.gap = meter.blocks = meter.missed = 0;
    if (!pass)
      bad++;
    return pass;
  }
  bool open(unsigned i = 0, bool small = false) {
    return time(small ? "presetOpen" : "open", i, 0, [&]() {
      return v.open(f[i], small ? tide::patch : tide::wave) &&
             f[i].size() == (small ? tide::small : tide::bytes);
    });
  }
  bool close(unsigned i = 0) {
    return time("close", i, 0, [&]() { return v.close(f[i]); });
  }
  bool seek(unsigned at, unsigned i = 0) {
    return time("seek", at, 0, [&]() { return v.seek(f[i], at); });
  }
  bool read(const char *op, unsigned at, unsigned n, unsigned want,
            unsigned i = 0, bool jump = false) {
    if (!time(op, at, n, [&]() {
          return (!jump || v.seek(f[i], at)) && f[i].position() == at &&
                 v.read(f[i], buf, n, actual) && actual == want;
        }))
      return false;
    // CRC is outside the API timing. Keep servicing the load during
    // consumption.
    for (unsigned j = 0; j < actual; j += 512) {
      digest = samples::update(digest, buf + j, std::min(512u, actual - j));
      if (!dev->poll())
        return false;
    }
    return true;
  }
  bool browse() {
    if (!time("dirOpen", 0, 0, [&]() { return v.browse(browser, tide::dir); }))
      return false;
    unsigned match = 0;
    for (unsigned i = 0; i < 3; i++) {
      r134::Event event{};
      if (!time("dirNext", i, 0, [&]() { return v.next(browser, event); }))
        return false;
      if (event == r134::Event::end)
        break;
      if (!strcmp(browser.walk.path, tide::wave))
        match |= 1;
      else if (!strcmp(browser.walk.path, tide::patch))
        match |= 2;
      else
        return false;
    }
    if (match != 3 || !browser.walk.complete ||
        !time("dirClose", 0, 0, [&]() { return v.close(browser); }))
      return false;
    r134::Stamp stamp{};
    if (!time("stat", 0, 0,
              [&]() {
                return v.stat(tide::wave, stamp) && stamp.size == tide::bytes;
              }) ||
        !time("presetStat", 0, 0, [&]() {
          return v.stat(tide::patch, stamp) && stamp.size == tide::small;
        }))
      return false;
    if (!open() || !read("firstByte", 0, 1, 1) || buf[0] != 'R' || !seek(509) ||
        !read("unaligned", 509, 2048, 2048) ||
        !tide::generate(false, 509, ref, 2048) || memcmp(ref, buf, 2048))
      return false;
    if (!seek(tide::bytes - 7) || !read("tail", tide::bytes - 7, 512, 7) ||
        !tide::generate(false, tide::bytes - 7, ref, 7) ||
        memcmp(ref, buf, 7) || !read("eof", tide::bytes, 512, 0) ||
        v.seek(f[0], tide::bytes + 1) || v.err != Error::range)
      return false;
    return close();
  }
  bool stream(unsigned kind) {
    unsigned n = kind == 1 ? 512 : kind == 3 ? tide::burst : 2048;
    unsigned times = kind == 3 ? 32 : kind == 4 ? 64 : 128;
    unsigned cursors = kind == 5 ? 4 : 1;
    for (unsigned i = 0; i < cursors; i++)
      if (!open(i))
        return false;
    if (kind <= 3) {
      // First pass after a fresh FatFs mount, then rewind on the same handle.
      for (unsigned pass = 0; pass < 2; pass++) {
        if (!seek(512))
          return false;
        for (unsigned i = 0; i < times; i++)
          if (!read(pass ? "warm" : "cold", 512 + i * n, n, n))
            return false;
      }
    } else {
      unsigned seed = tide::seed;
      for (unsigned i = 0; i < times; i++) {
        unsigned at =
            kind == 4 ? tide::randomOffset(seed) : tide::interleaved(i);
        if (!read(kind == 4 ? "random" : "interleave", at, n, n, i % cursors,
                  true))
          return false;
      }
    }
    for (unsigned i = 0; i < cursors; i++)
      if (!close(i))
        return false;
    return true;
  }
#if !FF_FS_READONLY
  bool save(Shield &lock) {
    if (!lock.reserve(v) ||
        !time("mkdir", 0, 0, [&]() { return v.newFolder(); }))
      return false;
    for (unsigned p = 0; p < 2; ++p) {
      unsigned size = p ? tide::small : tide::bytes;
      if (!time(p ? "presetNew" : "new", 0, 0,
                [&]() { return v.create(f[0], p ? tide::patch : tide::wave); }))
        return false;
      for (unsigned j = 0; j < size; j += tide::burst) {
        unsigned n = std::min(tide::burst, size - j);
        if (!tide::generate(p, j, buf, n))
          return false;
        digest = samples::update(digest, buf, n);
        if (!time(p ? "presetSave" : "save", j, n, [&]() {
              return v.write(f[0], buf, n, actual) && actual == n;
            }))
          return false;
      }
      if (!time(p ? "presetSync" : "sync", 0, 0,
                [&]() { return v.sync(f[0]); }) ||
          !time(p ? "presetClose" : "saveClose", 0, 0,
                [&]() { return v.close(f[0]); }))
        return false;
    }
    return true;
  }
#endif
  bool verify() {
    for (unsigned p = 0; p < 2; ++p) {
      unsigned size = p ? tide::small : tide::bytes;
      if (!open(0, p))
        return false;
      for (unsigned j = 0; j < size; j += tide::burst) {
        unsigned n = std::min(tide::burst, size - j);
        if (!read(p ? "presetCheck" : "verify", j, n, n) ||
            !tide::generate(p, j, ref, n) || memcmp(ref, buf, n))
          return false;
      }
      if (!close())
        return false;
    }
    return true;
  }
  // 0 metadata, 1..3 sequential, 4 random, 5 interleaved, 6 save, 7 check.
  // The provider stays selected across batches. All FatFs state is fresh.
  bool run(Device &d, unsigned kind, bool load, Shield *lock = nullptr) {
    dev = &d;
    count = bad = 0;
    digest = ~0u;
    if (kind > 7 || (kind == 6 && (!lock || load)))
      return false;
    meter.start(d, load);
    lastEnd = meter.last;
    bool ok = time("mount", 0, 0, [&]() { return v.mount(d, kind == 6); });
    if (ok)
      switch (kind) {
      case 0:
        ok = browse();
        break;
#if !FF_FS_READONLY
      case 6:
        ok = save(*lock);
        break;
#else
      case 6:
        ok = false;
        break;
#endif
      case 7:
        ok = verify();
        break;
      default:
        ok = stream(kind);
        break;
      }
    if (lock)
      lock->allow = false;
    bool clean = !v.handles;
    v.detach();
    meter.stop();
    digest = ~digest;
    return ok && clean && !bad && digest == expectedCRC[kind];
  }
};
} // namespace files
