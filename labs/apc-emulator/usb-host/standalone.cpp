// Waveshare RP2350-USB-C 34641. Native USB Host, GP12/13 left alone.
// Core 0 owns USB. Core 1 owns both panels and all musical state.
#include "hardware/watchdog.h"
#include "host/hcd.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "pico/util/queue.h"
#include "standalone.hpp"
#include "speaker.hpp"
#include "status.hpp"
#include "tusb.h"

namespace {
using namespace standalone;
Music music;
queue_t commands, packets;
constexpr Byte absent = 255;
Byte mk2 = absent, synth = absent, notes[128]{};
uint16_t lamps[55];
uint32_t session = 1, lastInput, lastAudioError;
void resetInput() { __atomic_store_n(&session, session + 1, __ATOMIC_RELEASE); }
void runInstrument() {
  music.panel.init();
  for (;;) {
    music.sync(__atomic_load_n(&session, __ATOMIC_ACQUIRE));
    Event e;
    while (queue_try_remove(&commands, &e)) {
      music.sync(__atomic_load_n(&session, __ATOMIC_ACQUIRE));
      music.event(e);
    }
    Packet p;
    music.render(p);
    queue_add_blocking(&packets, &p);
  }
}
void feedback(const Packet *src) {
  if (mk2 != absent && src) {
    for (unsigned i = 0; i < 55; ++i) {
      auto data = src->lamps[i];
      uint16_t value = data[1] * 256 + data[3];
      if (lamps[i] == value)
        continue;
      if (!tuh_midi_packet_write(mk2, data))
        break;
      lamps[i] = value;
    }
    tuh_midi_write_flush(mk2);
  }
  if (synth == absent)
    return;
  // Release first and retry unsent edges on the next packet.
  for (int on = 0; on <= 1; ++on)
    for (int n = 0; n < 128; ++n) {
      Byte next = src ? src->destinations[n] : 0;
      if (next == notes[n])
        continue;
      for (int c = 0; c < 8; ++c) {
        int bit = 1 << c;
        if (!((next ^ notes[n]) & bit) || bool(next & bit) != bool(on))
          continue;
        Byte msg[4] = {Byte(8 + on), Byte((on ? 0x90 : 0x80) + c), Byte(n),
                       Byte(on ? src->velocity[n] : 0)};
        if (!tuh_midi_packet_write(synth, msg)) {
          tuh_midi_write_flush(synth);
          return;
        }
        notes[n] ^= bit;
      }
    }
  tuh_midi_write_flush(synth);
}
} // namespace

extern "C" {
bool tuh_enum_descriptor_configuration_cb(
    uint8_t a, uint8_t, const tusb_desc_configuration_t *cfg) {
  if (cfg->wTotalLength <= CFG_TUH_ENUMERATION_BUFSIZE)
    output.descriptor(a, reinterpret_cast<const Byte *>(cfg),
                      cfg->wTotalLength);
  return true;
}
void tuh_mount_cb(uint8_t a) { output.mount(a); }
void tuh_umount_cb(uint8_t a) { output.unplug(a); }
void tuh_midi_mount_cb(uint8_t idx, const tuh_midi_mount_cb_t *it) {
  uint16_t vid, pid;
  if (!tuh_vid_pid_get(it->daddr, &vid, &pid))
    return;
  if (vid == 0x09e8 && pid == 0x004e) {
    if (mk2 == absent && it->rx_cable_count >= 2 && it->tx_cable_count >= 2) {
      resetInput();
      mk2 = idx;
      memset(lamps, 0xff, sizeof lamps);
    }
  } else if (synth == absent && it->tx_cable_count) {
    synth = idx;
    memset(notes, 0, sizeof notes);
  }
}
void tuh_midi_umount_cb(uint8_t idx) {
  if (idx == mk2) {
    mk2 = absent;
    resetInput();
  }
  if (idx == synth)
    synth = absent;
}
void tuh_midi_rx_cb(uint8_t idx, uint32_t) {
  Event event{};
  while (tuh_midi_packet_read(idx, event.midi)) {
    if (idx != mk2)
      continue;
    event.generation = session;
    if (!queue_try_add(&commands, &event))
      resetInput();
    lastInput = time_us_32();
  }
}
}

// Keep the packet handoff accessible in the linked image for Cortex-M33 replay.
extern "C" __attribute__((noinline)) unsigned
dispatchPacket(const Packet *current, uint32_t now) {
  const Packet *src = current && current->generation == session && mk2 != absent
                          ? current
                          : nullptr;
  static uint32_t failures;
  output.send(src, now);
  if (output.errors + output.missed != failures || !current)
    lastAudioError = now;
  failures = output.errors + output.missed;
  if (current || mk2 == absent)
    feedback(src);
  bool fault =
      output.fault(now) || (lastAudioError && now - lastAudioError < 2400000);
  return mk2 == absent ? 2 : fault ? 4 : output.active() ? 0 : 3;
}

int main() {
  watchdog_enable(4000, true);
  beginLight();
  queue_init(&commands, sizeof(Event), 128);
  queue_init(&packets, sizeof(Packet), 3);
  alignas(32) static uint32_t musicStack[4096];
  multicore_launch_core1_with_stack(runInstrument, musicStack,
                                    sizeof musicStack);
  tusb_rhport_init_t host{TUSB_ROLE_HOST, TUSB_SPEED_FULL};
  if (!tusb_init(0, &host))
    return 1;
  uint32_t lastFrame = ~0u, lastTick = 0, healthy = time_us_32();
  Packet current{};
  for (;;) {
    tuh_task_ext(0, false);
    const auto now = time_us_32();
    const auto frame = hcd_frame_number(0) & 2047u;
    // Keep the sequencer running while no USB bus clock is present.
    if (frame == lastFrame &&
        now - lastTick < (output.active() ? 2500u : 1000u))
      continue;
    lastFrame = frame;
    lastTick = now;
    bool got = queue_try_remove(&packets, &current);
    if (got)
      healthy = now;
    if (now - healthy < 1000000)
      watchdog_update();
    unsigned flashes = dispatchPacket(got ? &current : nullptr, now);
    statusLight(now, flashes, lastInput && now - lastInput < 100000);
  }
}
