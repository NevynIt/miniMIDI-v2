// Standalone exercise, USB CDC terminal only. No audio codec or MIDI host.
#include "pico/stdlib.h"
#include "patchbay/engine.hpp"
#include <cstdio>

using namespace patchbay;
namespace {
Engine rig;
Id keys, glass, take, sound, monitor, usb;
bool enabled = true, feedback = false;
void harmony(void *, Block &b, unsigned, float) {
  if (!b.count)
    return;
  auto first = b.events[0];
  b.count = 0;
  const unsigned chord[] = {2, 6, 9};
  for (unsigned d : chord) {
    first.a = 60 + d;
    b.push(first);
  }
}
void half(void *, Block &b, unsigned n, float) {
  for (unsigned i = 0; i < n; ++i)
    b.pcm[i] *= .5f;
}
void patch() {
  auto &w = rig.edit();
  w.set({keys, glass}, enabled);
  w.set({keys, take, true}, true);
  w.set({sound, monitor}, true);
  w.set({sound, usb}, true);
  if (rig.submit() != Error::ok)
    std::puts("Rejected wiring");
}
void printHelp() {
  std::printf("\nminiMIDI Patchbay | engine %u B | mono audio and MIDI loop\n",
              unsigned(sizeof(rig)));
  std::puts("m toggle synth cable | f toggle feedback | p panic | r resume | s play | ? help");
}
struct Echo {
  Id in, out;
} echo;
void copyNotes(void *ctx, Engine &e) {
  auto &p = *static_cast<Echo *>(ctx);
  auto &input = e.block(p.in);
  for (unsigned i = 0; i < input.count; ++i)
    e.block(p.out).push(input.events[i]);
}
void loopPatch() {
  auto &w = rig.edit();
  w.set({keys, echo.in, true}, feedback);
  w.set({echo.out, echo.in}, feedback);
  w.set({echo.out, glass}, feedback);
  if (rig.submit() != Error::ok)
    std::puts("Rejected feedback request");
}
void setup() {
  keys = rig.port(rig.node(), Side::source, Kind::midi, "Keys");
  glass = rig.port(rig.node(), Side::sink, Kind::midi, "Synth");
  take = rig.port(rig.node(), Side::sink, Kind::midi, "Take");
  sound = rig.port(rig.node(), Side::source, Kind::audio, "Audio");
  monitor = rig.port(rig.node(), Side::sink, Kind::audio, "L");
  usb = rig.port(rig.node(), Side::sink, Kind::audio, "USB");
  auto id = rig.node(copyNotes, &echo);
  echo.in = rig.port(id, Side::sink, Kind::midi, "Echo send");
  echo.out = rig.port(id, Side::source, Kind::midi, "Echo return");
  auto &w = rig.edit();
  w.chains[keys].add({Kind::midi, harmony});
  w.chains[usb].add({Kind::audio, half});
  rig.submit();
  patch();
}
} // namespace
int main() {
  stdio_init_all();
  gpio_init(PICO_DEFAULT_LED_PIN);
  gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
  setup();
  bool trigger = true, visible = false;
  uint64_t next = time_us_64(), pulse = 0, ledUntil = 0;
  unsigned peak = 0, late = 0;
  while (true) {
    uint64_t now = time_us_64();
    if (now < next) {
      tight_loop_contents();
      continue;
    }
    if (now >= next + 1000) {
      ++late;
      next = now;
    }
    next += 1000;
    bool connected = stdio_usb_connected();
    if (connected && !visible) {
      printHelp();
      trigger = true;
    }
    visible = connected;
    int key = getchar_timeout_us(0);
    switch (key) {
    case 'p':
      rig.panic();
      ledUntil = 0;
      trigger = true;
      break;
    case 'r':
      rig.resume();
      trigger = true;
      break;
    case 'm':
      enabled = !enabled;
      patch();
      trigger = true;
      break;
    case 'f':
      feedback = !feedback;
      loopPatch();
      trigger = true;
      break;
    case 's':
      trigger = true;
      break;
    case '?':
      printHelp();
      break;
    }
    if (now >= pulse) {
      trigger = true;
      pulse = now + 1000000;
    }
    auto start = time_us_64();
    rig.begin(48);
    if (trigger && !rig.muted()) {
      rig.send(keys, {4, 0x90, 60, 101});
      rig.block(sound).pcm[0] = .5f;
    }
    rig.run();
    unsigned elapsed = time_us_64() - start;
    if (elapsed > peak)
      peak = elapsed;
    if (trigger) {
      auto &b = rig.block(glass);
      if (b.count)
        ledUntil = now + 100000;
      if (visible) {
        std::printf("%s | synth %u", rig.muted() ? "PANIC" : "LIVE", b.count);
        for (unsigned i = 0; i < b.count && i < 3; i++)
          std::printf(" %u", b.events[i].a);
        std::printf(
            " | dry %u | mono L/USB %d/%d (milli) | delays %u | drops %lu | peak %u us | late %u\n",
            rig.block(take).count, int(1000 * rig.block(monitor).pcm[0]),
            int(1000 * rig.block(usb).pcm[0]), rig.delays(), (unsigned long)rig.stats().dropped,
            peak, late);
      }
      trigger = false;
      peak = late = 0;
    }
    gpio_put(PICO_DEFAULT_LED_PIN, now < ledUntil);
  }
}
