// Night Ferry. The USB core owns TinyUSB and the terminal. The other core
// owns the entire Patchbay and emits one 64-frame block every 1 1/3 ms.
#define MM_INCLUDE_DESCRIPTORS
#include "profile.h"
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "pico/unique_id.h"
#include "hardware/structs/usb.h"
#include "hardware/structs/usb_dpram.h"
#include "tusb.h"
#include "audio.hpp"
#include "protocol.hpp"
#include <algorithm>
#include <cstring>

extern void pico_drive_mount();
namespace {
using ferry::Frame;
using ferry::samples;
using patchbay::Event;
static_assert(MM_CHANNELS == 2 && MM_MIDI_PORTS == 2 && sizeof(Frame) == 4);
constexpr unsigned Recording = 1, Playing = 2;
using Queue = mm::Ring<Frame>;
Queue play, record;
mm::Clock rx_clock, tx_clock;
bool primed = false, capture_armed = false;
struct {
  uint32_t streaming = 0, depth = 3, gate = 0, attached = 0;
} control;
struct {
  uint32_t under = 0, over = 0, rx = 0, tx = 0, rxPackets = 0, txPackets = 0, late = 0,
           longestRx = 0, longestTx = 0;
  uint32_t feedback = 0, bad = 0, drops = 0;
} stats;
uint32_t now() { return time_us_32(); }
uint32_t get(const uint32_t &x) { return Queue::read(x); }
void put(uint32_t &x, uint32_t v) { Queue::publish(x, v); }

struct Midi {
  Event event;
  uint32_t gate;
};
mm::Ring<Midi, 128> incoming, outgoing;
mm::Ring<ferry::Edit, 32> edits;
critical_section_t lock;
using ferry::Snapshot;
Snapshot published;
// Audio-core-only state.
ferry::Rig rig;
uint32_t frameGate = 0, missedMidi = 0;
void outputMidi(int port, Event e) {
  if (!get(control.attached))
    return;
  e.cable = port;
  Midi packet{e, frameGate};
  if (!outgoing.push(&packet, 1))
    ++missedMidi;
}

void audioCore() {
  Snapshot state;
  if (!rig.init()) {
    critical_section_enter_blocking(&lock);
    published.faults = 1;
    critical_section_exit(&lock);
    return;
  }
  Frame in[samples]{}, out[samples]{};
  Event keys[16]{};
  bool ready = false;
  uint32_t target = now(), frac = 0;
  while (true) {
    // Absolute deadlines avoid tempo drift from rounding 64/48000 seconds.
    while (int32_t(now() - target) < 0)
      tight_loop_contents();
    const auto streaming = get(control.streaming), gate = get(control.gate);
    if (gate != frameGate) {
      if ((frameGate >> 1) != (gate >> 1)) {
        rig.edit({ferry::Panic});
        play.discard();
        ready = false;
      }
      if (!(gate & 1))
        rig.edit({ferry::Resume});
      frameGate = gate;
    }
    ferry::Edit edit{};
    if (edits.pop(&edit, 1) && !rig.edit(edit))
      ++state.faults;
    unsigned n = 0;
    Midi packet;
    for (unsigned i = 0; i < 16 && incoming.pop(&packet, 1); ++i)
      if (packet.gate == gate && !(gate & 1))
        keys[n++] = packet.event;
    bool valid = false;
    if ((streaming & Playing) && !(gate & 1)) {
      if (!ready && play.size() >= 144)
        ready = true;
      if (ready && !(valid = play.pop(in, samples))) {
        ready = false;
        ++state.under;
      }
    } else {
      ready = false;
      play.discard();
    }
    if (!rig.render(valid ? in : nullptr, out, keys, n, outputMidi)) {
      ++state.faults;
      rig.reset();
      std::fill_n(out, samples, Frame{});
    }
    if ((streaming & Recording) && gate == get(control.gate) && !record.push(out, samples))
      ++state.over;
    state.show = rig.status();
    state.lost = missedMidi;
    ++state.blocks;
    const auto &s = state.show;
    gpio_put(PICO_DEFAULT_LED_PIN, !s.muted && s.playing && ((s.position & 3) == 0));
    const uint32_t elapsed = now() - target;
    state.worst = std::max(state.worst, elapsed);
    target += 1333;
    if (++frac == 3) {
      ++target;
      frac = 0;
    }
    if (int32_t(now() - target) >= 0) {
      ++state.late;
      target = now();
    }
    critical_section_enter_blocking(&lock);
    published = state;
    critical_section_exit(&lock);
  }
}

void status() {
  Snapshot snapshot;
  critical_section_enter_blocking(&lock);
  snapshot = published;
  critical_section_exit(&lock);
  char line[ferry::replySize];
  const auto bytes = ferry::statusLine(line, snapshot, stats.drops, stats.under, stats.over,
                                       get(control.streaming), stats.bad);
  if (bytes && tud_cdc_write_available() >= bytes)
    tud_cdc_write(line, bytes);
}
bool send(Event e) {
  if (get(control.gate) & 1)
    return true;
  Midi packet{e, get(control.gate)};
  if (incoming.push(&packet, 1))
    return true;
  ++stats.drops;
  return false;
}
// Only the USB core touches host channels. A missed external release is
// possible if the host is no longer listening. Never block local recovery.
uint16_t active[2]{}, silence[2]{};
void panic() {
  auto old = get(control.gate);
  put(control.gate, (old + 2u) | 1u);
  record.discard();
  primed = false;
  outgoing.discard();
  for (unsigned i = 0; i < 2; ++i) {
    silence[i] |= active[i];
    active[i] = 0;
  }
}
void command(const char *line) {
  if (!std::strcmp(line, "status")) {
    status();
    return;
  }
  Event note{};
  ferry::Edit edit{};
  bool ok = false;
  if (ferry::keyCommand(line, note)) {
    ok = send(note);
  } else if (ferry::parse(line, edit)) {
    if (edit.op == ferry::Panic) {
      panic();
      ok = true;
    } else if (edit.op == ferry::Resume) {
      put(control.gate, get(control.gate) & ~1u);
      ok = true;
    } else
      ok = edits.push(&edit, 1);
  }
  tud_cdc_write_str(ok ? "OK\n" : "ERR\n");
}
void service() {
  uint8_t packet[4]{};
  for (int i = 0; i < 32 && tud_midi_packet_read(packet); ++i) {
    auto port = uint8_t(packet[0] >> 4), code = uint8_t(packet[0] & 15);
    if (port >= 2 || code != (packet[1] >> 4) || code < 8 || code > 14 || packet[2] >= 128 ||
        packet[3] >= 128)
      continue;
    send({0, packet[1], packet[2], packet[3], port});
  }
  static char line[80];
  static unsigned length = 0;
  static bool invalid = false;
  while (tud_cdc_available() && tud_cdc_write_available() >= ferry::replySize) {
    int c = tud_cdc_read_char();
    if (c == '\n' || c == '\r') {
      if (length || invalid) {
        line[length] = 0;
        command(invalid ? "" : line);
        length = 0;
        invalid = false;
        tud_cdc_write_flush();
      }
    } else if (c >= 32 && c <= 126 && length < sizeof(line) - 1)
      line[length++] = c;
    else
      invalid = true;
  }
  for (unsigned i = 0; i < 2; ++i)
    if (silence[i]) {
      unsigned ch = __builtin_ctz(silence[i]);
      uint8_t off[] = {uint8_t(i * 16 + 11), uint8_t(176 + ch), 120, 0};
      if (!tud_midi_packet_write(off))
        return;
      silence[i] &= ~(1u << ch);
      return;
    }
  Midi m;
  for (int i = 0; i < 16 && outgoing.pop(&m, 1); ++i) {
    const auto &e = m.event;
    if (m.gate != get(control.gate))
      continue;
    uint8_t out[] = {uint8_t(e.cable * 16 + (e.status >> 4)), e.status, e.a, e.b};
    if (!tud_midi_packet_write(out))
      ++stats.drops;
    else if (e.attack())
      active[e.cable] |= 1u << (e.status & 15);
  }
}
} // namespace
extern "C" {
#include "usb-callbacks.inc"
void tud_mount_cb() {
  pico_drive_mount();
  put(control.attached, 1);
}
void tud_umount_cb() {
  put(control.attached, 0);
  put(control.streaming, 0);
  capture_armed = false;
  primed = false;
  outgoing.discard();
  for (auto &c : active)
    c = 0;
  for (auto &c : silence)
    c = 0;
}
}
int main() {
  critical_section_init(&lock);
  gpio_init(PICO_DEFAULT_LED_PIN);
  gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
  alignas(8) static uint32_t audioStack[2048];
  multicore_launch_core1_with_stack(audioCore, audioStack, sizeof audioStack);
  tusb_init();
  while (true) {
    if (tud_task_event_ready())
      tud_task_ext(0, false);
    if (tud_mounted())
      service();
    tight_loop_contents();
  }
}
