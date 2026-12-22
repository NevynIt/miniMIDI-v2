#pragma once
#include "audio.hpp"
#include "card.hpp"
#include "score.hpp"
#include "target.h"
#include "bankshield.hpp"
#include "traffic.hpp"
namespace concert {
#include "score139.inc"
static unsigned stateClock;
enum { waiting, play, complete, bail };
static unsigned current() {
  return __atomic_load_n(&stateClock, __ATOMIC_ACQUIRE);
}
static void signal(unsigned x) {
  __atomic_store_n(&stateClock, x, __ATOMIC_RELEASE);
  __sev();
}
static unsigned halt;
static void perform() {
  for (;;) {
    if (current() != play) {
      __wfe();
      continue;
    }
    bool ok = true;
    startClock();
    render();
    while (running && ok)
      ok = !__atomic_load_n(&halt, __ATOMIC_ACQUIRE) && refill();
    while (ok && int32_t(now() - nextBlock) < 0)
      tight_loop_contents();
    run.elapsed = now() - run.start;
    drain();
    signal(ok ? complete : bail);
  }
}
static char out[900];
static bool score(unsigned p, unsigned mode, unsigned n, unsigned pages,
                  bool mixed) {
  if (p > 6 || mode > 3 || n < 1 || n > 8 || (pages != 8 && pages != 64) ||
      !selectPatch(p, pages, pages == 8 ? 5 : 16))
    return false;
#ifdef MODE_library
  if (p == 6) {
    localVelocity = 0;
    for (unsigned i = 0; i < slot.s.zones; i++) {
      const auto &z = player.index.zones[i];
      if (!(z.trigger & 1) && z.position <= 1 && z.high) {
        localKey = std::clamp(unsigned(z.root), unsigned(z.lo), unsigned(z.hi));
        localVelocity =
            std::clamp(72u, std::max(1u, unsigned(z.low)), unsigned(z.high));
        break;
      }
    }
    if (!localVelocity)
      return false;
  }
#endif
  scripted = true;
  run.mode = mode;
  run.keys = n;
  if (mixed && !traffic::arm())
    return false;
  unsigned beginCost = cost;
  high = 0;
  signal(play);
  while (current() == play) {
    if (!disk.poll())
      __atomic_store_n(&halt, 1, __ATOMIC_RELEASE);
    if (status() == loading) {
#include "loader.inc"
    }
  }
  auto dt = cost - beginCost, peakCost = unsigned(high);
  bool ok = current() == complete && disk.same();
  signal(waiting);
  if (mixed)
    traffic::stop();
  report(out, sizeof out, ok);
  if (auto end = strchr(out, '\n'))
    *end = 0;
  if (p < 6)
    say("%s mixed=%u irq=%u high=%u", out, mixed, dt, peakCost);
  else {
    unsigned held = 0;
    for (auto &k : player.keys)
      held += k.down;
    say("PRIVATE ok=%u attacks=%u peak=%u nonzero=%u bytes=%u starve=%u "
        "late=%u held=%u active=%u",
        ok, player.stats.attacks, player.stats.peakVoices, !!run.peak,
        run.bytes, player.stats.starved, run.late, held, player.active());
  }
  quiet();
  return ok;
}
static bool line(char *s, unsigned cap, unsigned timeout = 30000) {
  unsigned n = 0, begin = ms();
  while (ms() - begin < timeout && disk.poll() && tud_cdc_connected()) {
    if (!tud_cdc_available())
      continue;
    int c = tud_cdc_read_char();
    if (c == '!' || n >= cap - 1)
      return false;
    if (c == '\n') {
      s[n] = 0;
      return true;
    }
    if (c > 31)
      s[n++] = char(c);
  }
  return false;
}
#ifdef MODE_prepare
#include "prepare140.inc"
#endif
static bool session() {
  markStack();
  if (!disk.start())
    return false;
#ifdef MODE_prepare
  if (!convert())
    return false;
#else
  unsigned t = now();
  if (!vol.mount(disk) || !verify())
    return false;
  verified = true;
  say("VERIFIED files=13 us=%u", now() - t);
#endif
  std::fill_n(workerStack, 2048, paint);
  multicore_launch_core1_with_stack(perform, workerStack, sizeof workerStack);
  disk.service = traffic::service;
  say("READY protected=%u writes=%u", !disk.writable(), disk.sectorWrites);
  char cmd[64];
  while (line(cmd, sizeof cmd)) {
    unsigned p, m, n, c, h;
    if (!strcmp(cmd, "finish"))
      return true;
    if (!strcmp(cmd, "library")) {
      browse(out, sizeof out);
      if (!verified || !library[0][0])
        return false;
      say("LIBRARY sf=1");
      continue;
    }
    if (sscanf(cmd, "score %u %u %u %u %u", &p, &m, &n, &c, &h) != 5 ||
        !score(p, m, n, c, h))
      return false;
  }
  return false;
}
} // namespace concert
#ifdef MODE_prepare
static const char action[] = "preview";
#else
static const char action[] = "open";
#endif
static bool run() { return concert::session(); }
