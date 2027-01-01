#pragma once
#include "tusb.h"

// One producer (the linked rack on core 1), one consumer (TinyUSB on core 0).
// The audio core must never wait for the computer or for a free USB endpoint.
namespace bridge {
using Byte = uint8_t;
enum Mode : Byte { off, events, notes };
inline Mode mode;
constexpr unsigned capacity = 256;
inline uint32_t fifo[capacity], put, take, lost;
inline Byte previous[128];
enum Input { keys, panel, tracks, generic, micro, pads };
inline uint16_t held[6][128];
inline void push(uint32_t message) {
  if (put - __atomic_load_n(&take, __ATOMIC_ACQUIRE) == capacity) {
    __atomic_store_n(&lost, 1, __ATOMIC_RELEASE);
    return;
  }
  fifo[put % capacity] = message;
  __atomic_store_n(&put, put + 1, __ATOMIC_RELEASE);
}
inline void reset() {
  if (mode == off)
    return;
  memset(previous, 0, sizeof previous);
  memset(held, 0, sizeof held);
  push(0); // ordered release on rack restart, panic or keyboard removal
}
// Only linked, channel-filtered MM2 events enter this merge. A detached
// virtual instrument releases its own notes without silencing a held MPK.
inline void publish(Input source, uint32_t msg) {
  if (!msg)
    return;
  unsigned status = msg >> 16, kind = status >> 4;
  unsigned n = (msg >> 8) & 127, bit = 1u << (status & 15);
  if (kind == 8 || kind == 9) {
    bool on = kind == 9 && (msg & 127);
    if (on)
      held[source][n] |= bit;
    else
      held[source][n] &= ~bit;
    for (auto &row : held)
      if (row != held[source] && (row[n] & bit))
        return;
  }
  if (kind == 11 && (n == 120 || n == 123)) {
    for (unsigned note = 0; note < 128; ++note)
      if (held[source][note] & bit)
        publish(source, ((status - 48) << 16) | (note << 8));
    return;
  }
  push(msg);
}
inline void detach(Input source) {
  for (unsigned n = 0; n < 128; n++)
    while (held[source][n]) {
      unsigned ch = __builtin_ctz(held[source][n]);
      publish(source, ((128 + ch) << 16) | (n << 8));
    }
}
// The generated MM2 direct path returns packed status/data/data in result.
// For a processed MIDI sink use the same velocity window as the web player.
inline void window(const Byte *keys) {
  if (mode != notes)
    return;
  for (int n = 0; n < 128; n++)
    if (previous[n] != keys[n]) {
      previous[n] = keys[n];
      push((keys[n] ? 0x900000 : 0x800000) | (n << 8) | keys[n]);
    }
}

// R177 cable 0 in both directions. PC packets go only to a writable host
// endpoint. Never send them through the rack or echo them to the computer.
inline Byte destination = 255, pending[4];
inline Byte writable[CFG_TUH_MIDI], wire[CFG_TUH_MIDI], nextWire[CFG_TUH_MIDI];
inline bool retry, overflow;
struct Release {
  unsigned used = 0, todo = 0;
  bool pedal = false;
  void arm() {
    todo |= used;
    used = 0;
  }
  void track(const Byte *packet) {
    if (packet[0] == 9 || packet[0] == 11)
      used |= 1u << (packet[1] & 15);
  }
  template <class Send> bool send(Send write) {
    auto channel = __builtin_ctz(todo);
    Byte panic[] = {11, Byte(176 + channel), Byte(pedal ? 123 : 64), 0};
    if (!write(panic))
      return false;
    if (pedal)
      todo &= todo - 1;
    pedal = !pedal;
    return true;
  }
};
inline Release hub, computer;
// Separate note cleanup for the direct jacks, independent of the rack mix.
inline Release directIn[CFG_TUH_MIDI], directOut[CFG_TUH_MIDI];
inline void tap(Byte idx, const Byte *msg) {
  if (!mode || msg[0] >> 4 != wire[idx] || !tud_midi_mounted() ||
      tud_suspended())
    return;
  auto &port = directIn[idx];
  Byte copy[] = {Byte((msg[0] & 15) | ((idx + 1) << 4)), msg[1], msg[2],
                 msg[3]};
  if (port.todo || !tud_midi_packet_write(copy)) {
    overflow = true;
    port.arm();
  } else {
    copy[0] &= 15;
    port.track(copy);
  }
}
inline void mount(Byte idx, Byte output) {
  directIn[idx].arm();
  directOut[idx] = {};
  if (retry && (pending[0] >> 4) == idx + 1)
    retry = false;
  nextWire[idx] = wire[idx];
  writable[idx] = output;
  if (idx == destination && !output) {
    hub = {};
    destination = 255;
    retry = false;
  }
  if (destination == 255)
    for (Byte i = 0; i < CFG_TUH_MIDI; ++i)
      if (writable[i]) {
        destination = i;
        break;
      }
}
inline void selectCable(Byte i, Byte cable) {
  nextWire[i] = cable;
  if (retry && (pending[0] >> 4) == i + 1)
    retry = false;
  directOut[i].arm();
  directIn[i].arm();
  if (!directOut[i].todo)
    wire[i] = cable;
}
inline void cleanup(bool online) {
  for (Byte i = 0; i < CFG_TUH_MIDI; ++i) {
    auto &in = directIn[i], &out = directOut[i];
    if (!online) {
      in.arm();
      out.arm();
    } else if (in.todo)
      in.send([i](const Byte *msg) {
        Byte p[] = {Byte(msg[0] | ((i + 1) << 4)), msg[1], msg[2], msg[3]};
        return tud_midi_packet_write(p);
      });
    if (out.todo && out.send([i](const Byte *msg) {
          Byte p[] = {Byte(msg[0] | (wire[i] << 4)), msg[1], msg[2], msg[3]};
          return tuh_midi_packet_write(i, p);
        }))
      tuh_midi_write_flush(i);
    if (!out.todo)
      wire[i] = nextWire[i];
  }
}
inline void toHub() {
  unsigned dirty = 0;
  for (int n = 0; n < 16; ++n) {
    if (hub.todo && destination != 255) {
      if (!hub.send([](const Byte *p) {
            return tuh_midi_packet_write(destination, p);
          }))
        break;
      dirty |= 1u << destination;
      continue;
    }
    if (!retry && !tud_midi_packet_read(pending))
      break;
    retry = false;
    Byte jack = pending[0] >> 4;
    Byte i = jack ? jack - 1 : destination;
    if (i >= CFG_TUH_MIDI)
      continue;
    Byte c = jack ? wire[i] : 0;
    if (c >= writable[i])
      continue;
    Byte packet[] = {Byte((pending[0] & 15) | (c << 4)), pending[1], pending[2],
                     pending[3]};
    if (directOut[i].todo || !tuh_midi_packet_write(i, packet)) {
      retry = true;
      break;
    }
    packet[0] &= 15;
    (jack ? directOut[i] : hub).track(packet);
    dirty |= 1u << i;
  }
  for (Byte i = 0; i < CFG_TUH_MIDI; ++i)
    if (dirty & (1u << i))
      tuh_midi_write_flush(i);
}
inline void service() {
  if (mode == off)
    return;
  const auto end = __atomic_load_n(&put, __ATOMIC_ACQUIRE);
  const bool online = tud_midi_mounted() && !tud_suspended();
  cleanup(online);
  if (!online) {
    __atomic_store_n(&take, end, __ATOMIC_RELEASE);
    retry = false;
    hub.arm();
    if (hub.todo && hub.send([](const Byte *packet) {
          return tuh_midi_packet_write(destination, packet);
        }))
      tuh_midi_write_flush(destination);
    computer.arm();
    return;
  }
  toHub();
  if (__atomic_exchange_n(&lost, 0, __ATOMIC_ACQ_REL)) {
    overflow = true;
    __atomic_store_n(&take, end, __ATOMIC_RELEASE);
    computer.arm();
  }
  for (int i = 0; i < 32; ++i) {
    if (computer.todo) {
      if (!computer.send(tud_midi_packet_write))
        break;
      continue;
    }
    if (take == end)
      break;
    auto msg = fifo[take % capacity];
    if (msg) {
      Byte status = msg >> 16;
      Byte cin = status == 0xf2 ? 3 : status >> 4;
      Byte packet[] = {cin, status, Byte(msg >> 8), Byte(msg)};
      if (!tud_midi_packet_write(packet))
        break;
      computer.track(packet);
    } else {
      computer.arm();
    }
    __atomic_store_n(&take, take + 1, __ATOMIC_RELEASE);
  }
}
} // namespace bridge
