#include "client.hpp"
#include "hardware/clocks.h"
#include "paced.hpp"
#include "phrase.hpp"
#include "pico/stdio_usb.h"
#include "pico/unique_id.h"
#include "sd.hpp"
#include "tusb.h"
#if !FF_FS_READONLY
#include "authorization.h"
#endif
using namespace files;
static PiZero card;
static Client app;
static Shield guard;
static Phrase music;
static Paced pace;
static bool checked, heard, owner, interrupted;
static unsigned limit;
extern "C" bool save_poll() {
  watchdog_update();
  tud_task_ext(0, false);
  if (tud_cdc_available()) {
    uint8_t c = 0;
    if (tud_cdc_read(&c, 1) == 1)
      interrupted = true;
  }
  if (!stdio_usb_connected() || int32_t(time_us_32() - limit) >= 0)
    interrupted = true;
  return !interrupted;
}
static void finish() {
  app.v.detach();
  card.stop();
  checked = heard = owner = false;
}
// Main loop hook. A removed host or abandoned session always releases SPI.
extern "C" void file_idle() {
  if (owner && (!stdio_usb_connected() || int32_t(time_us_32() - limit) >= 0))
    finish();
}
static bool realSample(unsigned &hits, unsigned &worst) {
  auto &v = app.v;
  auto &walk = app.browser;
  auto &f = app.f[0];
  auto *p = app.buf;
  if (!v.mount(card) || !v.browse(walk))
    return false;
  for (unsigned i = 0; i < 2048 && hits < 3; i++) {
    r134::Event event;
    if (!v.next(walk, event, true) || !card.poll())
      return false;
    if (event == r134::Event::end)
      break;
    if (event != r134::Event::other || !r134::suffix(walk.walk.path, ".wav") ||
        !strncmp(walk.walk.path, tide::dir, 8))
      continue;
    if (!v.open(f, walk.walk.path))
      return false;
    bool format = false;
    if (f.size() >= 44 && v.at(f, 0, p, 12) && !memcmp(p, "RIFF", 4) &&
        !memcmp(p + 8, "WAVE", 4)) {
      unsigned at = 12;
      for (unsigned j = 0; j < 64 && at <= f.size() - 8; j++) {
        if (!v.at(f, at, p, 8))
          return false;
        auto size = u32(p + 4);
        at += 8;
        if (size > f.size() - at)
          break;
        if (!memcmp(p, "fmt ", 4) && size >= 16) {
          if (!v.at(f, at, p, 16))
            return false;
          format = u16(p) == 1 && u16(p + 2) == 2 && u32(p + 4) == 48000 &&
                   u16(p + 12) == 6 && u16(p + 14) == 24;
        } else if (!memcmp(p, "data", 4) && format && size >= 4096) {
          for (unsigned pass = 0; pass < 2; pass++) {
            auto t = card.us();
            if (!v.at(f, at + 2048, pass ? app.ref : p, 2048))
              return false;
            worst = std::max(worst, unsigned(card.us() - t));
          }
          if (memcmp(p, app.ref, 2048) ||
              std::all_of(p, p + 2048, [](uint8_t b) { return b == 0; }))
            return false;
          ++hits;
          break;
        }
        if (size == f.size() - at)
          break;
        at += size + (size & 1);
      }
    }
    if (!v.close(f))
      return false;
  }
  memset(app.buf, 0, sizeof app.buf);
  memset(app.ref, 0, sizeof app.ref);
  return v.close(walk) && hits == 3;
}
static void report(char *out, size_t cap, bool ok, unsigned kind) {
  snprintf(out, cap,
           "RUN ok=%u kind=%u rows=%u crc=%08x error=%u failures=%u "
           "render_us=%u sectors=%u programmed=%u syncs=%u\n",
           ok, kind, app.count, app.digest, unsigned(app.v.err), app.bad,
           app.meter.peak, card.sectorReads, card.sectorWrites,
           unsigned(card.flushes));
}
extern "C" bool file_command(const char *s, char *out, size_t cap) {
  unsigned kind, load, index;
  if (!strcmp(s, "stop138") || !strcmp(s, "off")) {
    finish();
    strcpy(out, "OK off\n");
    return true;
  }
  if (!strcmp(s, "start138")) {
    finish();
    card.service = save_poll;
    limit = time_us_32() + 90000000;
    interrupted = false;
    unsigned t = card.us();
    owner = card.start();
    unsigned elapsed = card.us() - t;
    snprintf(out, cap,
             "START ok=%u discovery_us=%u capacity=%lu cid=%08x cpu=%lu "
             "spi=%lu client=%u service=%u phrase=%u guard=%u\n",
             owner, elapsed, (unsigned long)card.capacity, card.crcCID,
             (unsigned long)clock_get_hz(clk_sys), (unsigned long)sd_speed(),
             unsigned(sizeof app), unsigned(sizeof app.v),
             unsigned(sizeof music), unsigned(sizeof guard));
    return true;
  }
  if (sscanf(s, "rows138 %u", &index) == 1) {
    size_t used = 0;
    for (unsigned j = 0; j < 8 && index < app.count; j++, index++) {
      auto &r = app.rows[index];
      used +=
          snprintf(out + used, cap - used, "%s%s,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u",
                   j ? ";" : "", r.op, r.offset, r.requested, r.bytes, r.us,
                   r.driver, r.span, r.gap, r.blocks, r.missed, r.error);
    }
    if (used + 1 >= cap)
      strcpy(out, "ERR overflow\n");
    else
      strcpy(out + used, "\n");
    return true;
  }
  if (!owner)
    return false;
  limit = time_us_32() + 90000000;
  if (!strcmp(s, "sd") || !strncmp(s, "read ", 5)) {
    strcpy(out, "BUSY\n");
    return true;
  }
  if (!strcmp(s, "audit138") || !strcmp(s, "post138")) {
    bool fresh = !strcmp(s, "audit138");
    auto t = card.us();
    auto &v = app.v;
    bool ok =
        card.same() && v.mount(card) && guard.audit(v, fresh) && card.same();
    v.detach();
    checked = ok && fresh;
    snprintf(out, cap,
             "FAT ok=%u clean=%u vol=%08x sectors=%u cluster=%u free=%u "
             "hint=%u need=%u slot=%u flags=%08x scan_us=%u worst512_us=%u\n",
             ok, guard.clean, guard.volid, guard.length, guard.csize,
             guard.free, guard.hint, guard.need, !!guard.root, guard.flags,
             unsigned(card.us() - t), card.maxBlock);
    if (!ok)
      finish();
    return true;
  }
  if (!strcmp(s, "wav138")) {
    unsigned hits = 0, worst = 0;
    heard = card.same() && realSample(hits, worst);
    app.v.detach();
    snprintf(out, cap,
             "WAV ok=%u matches=%u stereo=1 bits=24 rate=48000 pair_bytes=2048 "
             "worst_us=%u\n",
             heard, hits, worst);
    if (!heard)
      finish();
    return true;
  }
  if (sscanf(s, "bench138 %u %u", &kind, &load) == 2 && kind < 8 && kind != 6 &&
      load <= 1) {
    bool ok = card.same() && app.run(card, kind, load);
    report(out, cap, ok, kind);
    if (!ok)
      finish();
    return true;
  }
  if (sscanf(s, "pace138 %u", &index) == 1 && index >= 2 && index <= 8) {
    bool ok = card.same() && pace.play(card, index, app.v, app.f[0]);
    snprintf(out, cap,
             "PACE ok=%u pages=%u prefill_us=%u elapsed_us=%u refills=%u "
             "frames=%u blocks=%u crc=%08x underruns=%u silent_frames=%u "
             "low_bytes=%u missed=%u gap_us=%u worst_read_us=%u buffer=%u\n",
             ok, index, pace.startup, pace.elapsed, pace.refills, pace.used / 6,
             pace.blocks, pace.crc, pace.underruns, pace.lost / 6, pace.low,
             pace.miss, pace.gap, pace.worst, unsigned(sizeof pace));
    if (!ok)
      finish();
    return true;
  }
  if (!strcmp(s, "phrase138")) {
    bool ok = card.same() && app.v.mount(card) &&
              music.play(app.v, [](const void *, size_t) {});
    app.v.detach();
    snprintf(out, cap,
             "PHRASE ok=%u crc=%08x pages=%u peak=%u missed=%u err=%u "
             "frames=76800\n",
             ok, music.crc, music.pages, music.peak, music.miss, music.error);
    if (!ok)
      finish();
    return true;
  }
#if !FF_FS_READONLY
  if (!strcmp(s, GRANT)) {
    static bool attempted = false;
    char id[17];
    pico_get_unique_board_id_string(id, sizeof id);
    bool ok = !attempted && checked && heard && !strcmp(id, TARGET_UID) &&
              card.crcCID == TARGET_CID && card.capacity == TARGET_SECTORS &&
              guard.volid == TARGET_VOLUME && guard.free == TARGET_FREE &&
              guard.csize == 32 && guard.length == 15117 &&
              guard.data == 34816 && guard.clean && card.same() &&
              !tud_midi_available() && sd_protect_commands() && card.same();
    attempted = true;
    if (ok) {
      card.fence = &guard;
      ok = app.run(card, 6, false, &guard);
      card.fence = nullptr;
    }
    report(out, cap, ok, 6);
    finish();
    return true;
  }
#endif
  return false;
}
