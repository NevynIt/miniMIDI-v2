// Compact Studio mapping using the R101/R110 physical coordinates. Consume
// directly on core 0 so Shift + Stop is independent of audio FIFO space.
#include "api.hpp"
#include "band.hpp"
#include "live.hpp"
#include "tusb.h"
#include "pico/stdlib.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
namespace pi {
namespace {
enum Source { local, bridge, host };
Source source;
enum Page {
  keys = 0,
  mixer = 2,
  scenes = 3,
  drums = 5,
  patches = 6,
  effects = 8,
  home = 12
};
constexpr const char *names[] = {"Keys",  "",      "Mixer", "Scenes", "",
                                 "Drums", "Voice", "",      "FX",     "",
                                 "",      "",      "Pages"};
Page page = keys, previous = keys;
bool pressed[128], used, playing, shift, synth;
uint8_t owner[128], pad[40];
unsigned generation, lights, packets, panics, scene, at = 55, next, mask;
std::atomic<unsigned> latched{}, volume{90};
unsigned coord(unsigned note) { return (4 - note / 8) * 8 + note % 8; }
unsigned lampNote(unsigned i) {
  return i < 40    ? coord(i)
         : i < 48  ? 64 + i - 40
         : i < 53  ? 82 + i - 48
         : i == 53 ? 91
                   : 93;
}
bool mapped(unsigned i) { return i <= effects && *names[i]; }
void repaint() { at = 0; }
void silence() {
  stopMusic();
  memset(owner, 0, sizeof owner);
  memset(pad, 0, sizeof pad);
  playing = false;
  repaint();
}
void lock() {
  latched.store(1);
  ++panics;
  silence();
}
void action(const char *fmt, unsigned a = 0, unsigned b = 0) {
  char line[52];
  snprintf(line, sizeof line, fmt, a, b);
  bool ok = false;
  if (band::command(line, ok) && ok)
    studio::arm();
}
void play(unsigned dest, unsigned status, unsigned n, unsigned v) {
  uint8_t p[] = {uint8_t((status >> 4) | 16), uint8_t(status), uint8_t(n),
                 uint8_t(v)};
  if (dest == 2)
    packet(p);
  else if (dest)
    key(dest == 3 ? 2 : 0, p);
}
void keyboard(unsigned status, unsigned n, unsigned v) {
  unsigned type = status >> 4;
  if (latched.load())
    return;
  unsigned dest = sampler() && !synth ? 2 : 1;
  if (type == 9 && v) {
    if (owner[n])
      play(owner[n], 128, n, 0);
    owner[n] = dest;
  } else if (type == 8 || type == 9) {
    if (owner[n])
      play(owner[n], status, n, v);
    owner[n] = 0;
    return;
  } else if (type == 11 && (n == 120 || n == 123)) {
    silence();
    return;
  } else if (type == 11 && n == 64 && v < 64) {
    play(1, status, n, v);
    if (sampler())
      play(2, status, n, v);
    return;
  }
  play(dest, status, n, v);
}
void panel(unsigned type, unsigned n, unsigned v) {
  if (type == 11) {
    int step = v < 64 ? int(v) : int(v) - 128;
    if (n == 55) {
      unsigned value = std::clamp(int(volume.load()) + step, 0, 127);
      volume.store(value);
      action("master %u", value);
    } else if (n >= 48 && n < 55 && !latched.load()) {
      if (n == 48)
        action("tempo %u",
               std::clamp(int(studio::read("seq", 2)) + step, 40, 220));
      else
        action("param %u %u", n % 2 ? 74 : 71,
               std::clamp(64 + step * 4, 0, 127));
    }
    return;
  }
  if (type != 8 && type != 9)
    return;
  bool on = type == 9 && v;
  if (pressed[n] == on)
    return;
  pressed[n] = on;
  if (n == 98) {
    shift = on;
    if (on)
      used = false;
    else if (!used) {
      if (page == home)
        page = previous;
      else {
        previous = page;
        page = home;
      }
    }
    repaint();
    return;
  }
  if (!on) {
    if (n < 40 && pad[n]) {
      play(pad[n], 128, 40 + n, 0);
      pad[n] = 0;
    }
    repaint();
    return;
  }
  if (shift)
    used = true;
  if (n == 81) {
    if (shift)
      lock();
    else
      silence();
    return;
  }
  if (n == 91 && latched.load()) {
    latched.store(0);
    repaint();
    return;
  }
  if (latched.load())
    return;
  if (n == 91) {
    playing = !playing;
    action(playing ? "start" : "halt");
  }
  if (n >= 82 && n <= 86 && page == scenes) {
    scene = n - 82;
    action("scene %u", scene);
  }
  if (n >= 64 && n < 71) {
    unsigned strip = n - 64;
    mask ^= 1u << strip;
    action((mask >> strip) & 1 ? "strip %u 100 64 1" : "strip %u 100 64 0",
           strip);
  }
  if (n < 40) {
    unsigned i = coord(n), col = i % 8, row = i / 8;
    if (page == home) {
      if (mapped(i))
        page = Page(i);
    } else if (page == keys) {
      pad[n] = sampler() && !synth ? 2 : 1;
      play(pad[n], 144, 40 + n, v);
    } else if (page == drums) {
      const uint8_t notes[] = {36, 38, 42, 46, 41, 43, 49, 51};
      play(3, 144, notes[col],
           std::min(127u, 24 + 24 * (4 - row) + (col & 1) * 7));
    } else if (page == scenes) {
      scene = row;
      action("scene %u", row);
    } else if (page == mixer) {
      unsigned value = 127 - row * 30;
      if (col < 7) {
        action("strip %u %u 64 0", col, value);
        mask &= ~(1u << col);
      } else {
        volume.store(value);
        action("master %u", value);
      }
    } else if (page == patches) {
      synth = col < 4;
      if (synth)
        play(1, 192, col, 0);
    } else if (page == effects && col < 4)
      action("bus 0 %u %u", col, 127 - row * 30);
  }
  repaint();
}
unsigned colour(unsigned i) {
  if (latched.load())
    return i == 53 ? 1 : 0;
  if (i >= 40) {
    if (i < 47)
      return (mask >> (i - 40)) & 1;
    if (i >= 48 && i < 53)
      return page == scenes && scene == i - 48;
    return i == 53 && playing;
  }
  if (pressed[coord(i)])
    return 3;
  if (page == home)
    return mapped(i) ? (i == previous ? 21 : 33) : 0;
  if (page == scenes)
    return i / 8 == scene ? 21 : 8;
  if (page == drums)
    return 5 + (4 - i / 8) * 4;
  if (page == patches)
    return (i % 8 < 4) == synth ? 21 : 49;
  if (page == effects)
    return i % 8 < 4 ? 37 : 0;
  return i % 12 == 8 ? 21 : 33;
}
} // namespace
unsigned sampleVolume() { return volume.load(); }
bool muted() { return latched.load(); }
void resetPanel(bool lost) {
  if (lost && source == host)
    silence();
  ++generation;
  memset(pressed, 0, sizeof pressed);
  page = keys;
  used = shift = synth = false;
  repaint();
}
void disconnectPanel() {
  if (source == bridge) {
    silence();
    source = local;
    resetPanel(false);
  }
}
void incoming(const uint8_t *p, bool apc) {
  if (source != host)
    return;
  ++packets;
  if (p[2] > 127 || p[3] > 127)
    return;
  if (apc && (p[0] >> 4) == 1)
    panel(p[1] >> 4, p[2], p[3]);
  else if ((p[0] >> 4) == 0)
    keyboard(p[1], p[2], p[3]);
}
bool nativePanel(const uint8_t *p) {
  if (source != bridge)
    return latched.load();
  ++packets;
  if (p[2] <= 127 && p[3] <= 127) {
    if (p[0] >> 4)
      panel(p[1] >> 4, p[2], p[3]);
    else
      keyboard(p[1], p[2], p[3]);
  }
  return true;
}
void panelPoll() {
  if (source == local || at == 55 || int32_t(time_us_32() - next) < 0)
    return;
  next = time_us_32() + 1000;
  for (unsigned i = 0; i < 8 && at < 55; i++) {
    uint8_t lamp[] = {0x19, uint8_t(at < 40 ? 0x96 : 0x90),
                      uint8_t(lampNote(at)), uint8_t(colour(at))};
    if (!(source == bridge ? tud_midi_packet_write(lamp) : hostLamp(lamp)))
      break;
    ++lights;
    ++at;
  }
}
bool panelCommand(const char *s) {
  const char *answer = "OK";
  char out[190];
  if (!strcmp(s, "apc")) {
    snprintf(out, sizeof out,
             "APC source=%s page=%s master=%u panic=%u stops=%u events=%u "
             "lamps=%u generation=%u playing=%u",
             source == host     ? "host"
             : source == bridge ? "bridge"
                                : "off",
             names[page], volume.load(), latched.load(), panics, packets,
             lights, generation, playing);
    answer = out;
  } else if (!strcmp(s, "apc repaint"))
    repaint();
  else if (!strcmp(s, "apc panic"))
    lock();
  else if (!strcmp(s, "apc bridge") || !strcmp(s, "apc host") ||
           !strcmp(s, "apc off")) {
    bool physical = !strcmp(s, "apc host");
    if (physical && !startHost())
      answer = "ERR PIO conflict";
    else {
      silence();
      source = physical ? host : !strcmp(s, "apc bridge") ? bridge : local;
      resetPanel(false);
      if (source == local)
        latched.store(0);
    }
  } else
    return false;
  tud_cdc_write_str(answer);
  tud_cdc_write_char('\n');
  return true;
}
} // namespace pi
