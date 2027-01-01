#pragma once
#include "bridge.hpp"

// Core 0. Keep USB device address, MIDI interface, USB cable and MIDI channel
// separate. The music core receives a stable input ID and its chosen rack bus.
namespace ports {
using Byte = uint8_t;
constexpr Byte count = CFG_TUH_MIDI;
constexpr Byte muted = 7;
struct Port {
  uint16_t vendor, product;
#if PICO_RP2040
  uint32_t notes;
  Byte address, note, channel;
  bool attempted;
  char name[48];
#endif
  Byte socket, itf, rx, tx, version, role[16];
};
inline Port list[count]{};
inline Byte roles, primary, revision;
inline bool any() {
  for (auto &p : list)
    if (p.rx)
      return true;
  return false;
}
inline void assign(Port &p) {
  // Reuse the captured APC identity from the standalone panel driver.
  const bool panel =
      p.vendor == 0x09e8 && p.product == 0x004e && p.rx == 2 && (roles & 1);
  Byte used = 0;
  for (auto &other : list)
    if (&p != &other && other.rx)
      used |= 1u << other.role[0];
  const Byte fallback = (used & (1u << primary)) && (roles & 16) ? 4 : primary;
  for (Byte c = 0; c < 16; ++c)
    p.role[c] = panel && c < 2 ? c : fallback;
}
inline void mount(Byte i, const tuh_midi_mount_cb_t &it) {
  auto &p = list[i];
  tuh_bus_info_t bus{};
  tuh_bus_info_get(it.daddr, &bus);
  uint16_t vid = 0, pid = 0;
  tuh_vid_pid_get(it.daddr, &vid, &pid);
  const bool same = p.version && p.vendor == vid && p.product == pid &&
                    p.socket == bus.hub_port && p.itf == it.bInterfaceNumber;
#if PICO_RP2040
  p.address = it.daddr;
  p.name[0] = 0;
  p.notes = p.note = p.channel = 0;
  p.attempted = false;
#endif
  p.vendor = vid;
  p.product = pid;
  p.socket = bus.hub_port;
  p.itf = it.bInterfaceNumber;
  p.version = revision = 1 + revision % 127;
  p.rx = it.rx_cable_count > 16 ? 16 : it.rx_cable_count;
  p.tx = it.tx_cable_count > 16 ? 16 : it.tx_cable_count;
  if (!same) {
    assign(p);
    bridge::wire[i] = 0;
  }
  bridge::mount(i, p.tx);
}
inline void unmount(Byte i) {
#if PICO_RP2040
  list[i].address = 0;
#endif
  list[i].rx = list[i].tx = 0;
  bridge::mount(i, 0);
}
// MMR1 periodically uses a non-pad label for one port. Audio and the lamp
// slice still travel in every frame. Old readers ignore label numbers >= 40.
extern "C" __attribute__((noinline)) void describeUSB(Byte *d) {
  static Byte tick, i, c;
  if (++tick < 17)
    return;
  tick = 0;
  const auto &p = list[i];
  d[7] = 127;
  Byte info[16] = {'H',
                   i,
                   p.socket,
                   p.itf,
                   Byte(p.vendor),
                   Byte(p.vendor >> 8),
                   Byte(p.product),
                   Byte(p.product >> 8),
                   p.rx,
                   p.tx,
                   c,
                   p.role[c],
                   roles,
                   bridge::wire[i],
                   p.version,
                   primary};
  memcpy(d + 16, info, sizeof info);
  if (++c >= p.rx) {
    c = 0;
    i = (i + 1) % count;
  }
}
} // namespace ports

// Core 1. A note remains held until every sender sharing its rack input
// releases it. Disconnect and reassignment release just that cable.
namespace owners {
using Byte = uint8_t;
struct Note {
  Byte id, role, channel, key;
};
inline Note notes[512];
inline unsigned used;
inline bool remove(unsigned i) {
  auto old = notes[i];
  notes[i] = notes[--used];
  for (unsigned j = 0; j < used; ++j)
    if (notes[j].key == old.key && notes[j].channel == old.channel &&
        notes[j].role == old.role)
      return false;
  return true;
}
template <class Send>
bool route(Byte id, Byte role, Byte status, Byte key, Byte value, Send send) {
  const Byte channel = status & 15, kind = status >> 4;
  if (!status || (kind == 11 && (key == 120 || key == 123))) {
    for (unsigned i = 0; i < used;) {
      const auto n = notes[i];
      if (n.id != id || (status && n.channel != channel)) {
        ++i;
        continue;
      }
      if (remove(i) && !send(n.role, 128 | n.channel, n.key, 0))
        return false;
    }
    return true;
  }
  if (kind == 8 || kind == 9) {
    const bool on = kind == 9 && value;
    unsigned i = 0;
    for (; i < used; ++i)
      if (notes[i].id == id && notes[i].key == key &&
          notes[i].channel == channel)
        break;
    if (!on) {
      if (i == used || !remove(i))
        return true;
    } else if (i == used) {
      if (used == sizeof notes / sizeof *notes)
        return true;
      notes[used++] = {id, role, channel, key};
    }
  }
  return send(role, status, key, value);
}
} // namespace owners
