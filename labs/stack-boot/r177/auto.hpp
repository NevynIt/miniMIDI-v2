#pragma once
#include "iso.h"
#include "stick.hpp"
namespace crossing {
enum Phase { Boot, Scan, Read, Ready, NoPanel, NoAudio, Fault, Paused };
inline unsigned light(Phase p, unsigned ms) {
  if (p == Ready)
    return 0x060000;
  if (p == Boot)
    return 0x000005;
  if (p == Scan)
    return ms % 500 < 125 ? 0x040400 : 0;
  if (p == Read)
    return ms % 200 < 100 ? 0x000007 : 0;
  return ms % 2400 < (unsigned(p) - 2) * 300 && ms % 300 < 130 ? 0x000600 : 0;
}
struct Auto {
  Phase phase = Boot;
  bool failed = false;
  unsigned cycles = 0;
  void step(Rig &r) {
    auto &io = r.io;
    if (r.toggle) {
      r.toggle = false;
      if (r.p.graph.muted()) {
        r.resume();
        r.p.enabled = true;
        failed = false;
        iso.muted = 0;
      } else
        r.panic();
    }
    if (r.p.graph.muted()) {
      if (r.writeSong) {
        if (phase != Read) {
          phase = Read;
          return;
        }
        r.writeSong = false;
        failed = !stick::save(r);
      }
      phase = failed ? Fault : Paused;
      return;
    }
    r.writeSong = false;
    ++cycles;
    for (auto &n : io.devices.hub.nodes)
      if (n.epoch) {
        for (unsigned i = 0; i < n.count; i++) {
          auto &o = n.options[i];
          bool apc = n.vid == 0x09e8 && n.pid == 0x004e;
          unsigned key = o.kind == Kind::Panel ? 103
                         : o.kind == Kind::MidiIn && !o.cable
                             ? (apc ? 102 : 104)
                         : o.kind == Kind::Storage ? drive
                         : Discovery::stereo(n, o) ? usbOut
                                                   : 0;
          if (!key)
            continue;
          bool known = false;
          for (auto &route : io.routes)
            if (route.choice.key == key)
              known = true;
          if (known)
            continue;
          auto rc = r.bind(key, n.epoch, i);
          if (rc != Code::Ok && rc != Code::Absent)
            failed = true;
          phase = Scan;
          return;
        }
      }
    if (io.devices.get(drive) && !io.drive.valid && !io.drive.pending &&
        !failed) {
      failed = io.prefetch(drive, 0) != Code::Ok;
      phase = Read;
      return;
    }
    if (io.drive.pending) {
      phase = Read;
      return;
    }
    if (!r.roles[1].generation || !r.roles[2].generation) {
      phase = cycles < 150 ? Scan : NoPanel;
      return;
    }
    if (!io.devices.get(usbOut)) {
      iso.muted = 0;
      phase = NoAudio;
      return;
    }
    if (failed) {
      phase = Fault;
      return;
    }
    if (!iso.mode) {
      if (iso.muted || iso.addr) {
        phase = Fault;
        return;
      }
      if (io.arm(usbOut, 16000) != Code::Ok) {
        phase = Fault;
        failed = true;
        return;
      }
      r.p.enabled = true;
    }
    phase = Ready;
  }
};
} // namespace crossing
#ifndef R163_REPLAY
#include "hardware/pio.h"
#include "pico/stdlib.h"
extern "C" void ws_slot();
static crossing::Auto head;
static void beginBoard(crossing::Rig &r) {
  static const uint16_t code[] = {0x6221, 0x1123, 0x1400, 0xa442};
  static const pio_program_t prog = {code, 4, 0};
  if (!pio_can_add_program(pio1, &prog)) {
    head.failed = true;
    return;
  }
  pio_add_program(pio1, &prog);
  pio_gpio_init(pio1, 16);
  pio_sm_set_consecutive_pindirs(pio1, 0, 16, 1, true);
  auto c = pio_get_default_sm_config();
  sm_config_set_wrap(&c, 0, 3);
  sm_config_set_sideset(&c, 1, false, false);
  sm_config_set_sideset_pins(&c, 16);
  sm_config_set_out_shift(&c, false, true, 24);
  sm_config_set_clkdiv(&c, 18);
  pio_sm_init(pio1, 0, 0, &c);
  pio_sm_set_enabled(pio1, 0, true);
  pio_sm_put(pio1, 0, crossing::light(crossing::Boot, 0) << 8);
  if (r.io.enable(r163::Host) != r158::Code::Ok)
    head.failed = true;
}
static void serviceBoard(crossing::Rig &r) {
  static uint32_t due = time_us_32() + 240000;
  uint32_t now = time_us_32();
  ws_slot();
  if (int32_t(now - due) < 0)
    return;
  due = now + 20000;
  head.step(r);
  if (!pio_sm_is_tx_fifo_full(pio1, 0))
    pio_sm_put(pio1, 0, crossing::light(head.phase, now / 1000) << 8);
}
#endif
