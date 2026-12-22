// R101 on WeAct. Only the "safe" profile is eligible under the R95 handback.
#include "hardware/clocks.h"
#ifndef APC_R105
#include "hardware/pio.h"
#endif
#include "hardware/structs/io_bank0.h"
#include "hardware/watchdog.h"
#include "pico/bootrom.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "pico/util/queue.h"
#define MM_INCLUDE_DESCRIPTORS
#include "player.hpp"
#include "profile.h"
#ifdef APC_R105
#ifdef APC_R135
#include "../r135/browser.hpp"
#include "../r135/fixtures.hpp"
#ifdef APC_DIRECT_READER
#include "../r135/raw_fixture.hpp"
#endif
#endif
#include "../r105/answer.hpp"
#include "../r105/native.hpp"
#include "../r105/r104/bus.hpp"
#ifdef APC_R135
#ifdef APC_DIRECT_READER
#define APC_BUILD "R135-raw"
#else
#define APC_BUILD "R135-mmi"
#endif
#else
#define APC_BUILD "R105"
#endif
#else
#include "r96/pico.hpp"
#define APC_BUILD "R101"
#endif
#include "tusb.h"
#if R101_SPEAKER
#include "r97/weact.hpp"
#endif
void pico_drive_mount();
namespace {
using live::byte;
using r101::block;
using r96::host;
using r96::Origin;
#if R101_SPEAKER
using Port = r97::WeAct;
auto &sink = r97::speaker;
#else
using Port = r101::Digital;
Port digital;
r97::Speaker<Port> sink(digital);
#endif
r101::Ingress<Port> ingress{sink};
r101::Player<Port> player(sink);
auto &panel = player.p;
struct PCM {
  int16_t samples[2 * block];
  uint32_t epoch;
};
queue_t audio;
std::atomic<bool> streaming{};
std::atomic<unsigned> heartbeat{}, overruns{}, lights[55]{}, worst{}, gaps{},
    peak{}, clip{}, master{}, attacks{}, status{}, cursor{}, shows{}, lost{},
    starved{}, command{}, commandEpoch{}, missed{};
enum Setup : unsigned { Idle, Pending, Applied, Playing };
std::atomic<unsigned> roleState{Idle};
live::DrumRoles nextRoles{};
unsigned clockReads{};
enum Request : unsigned { None, Show, Play, Stop, HaloOn, HaloOff };
#ifdef APC_R105
r105::Answer answer;
halo::Bus linkBus;
#ifdef APC_R135
#ifdef APC_DIRECT_READER
r135::Reader134<r135::fixture::Catalog> reader;
#else
r135::fixture::Reader reader;
#endif
r135::Browser library(panel.m.library, reader);
r113::PlayerView view;
r113::Screen screen;
r113::PicoBus oled;
void pollLibrary(uint32_t now) {
  static uint32_t last, drawn;
  static r113::View current;
  if (now - last < 100 || !heartbeat.load(std::memory_order_relaxed)) return;
  last = now;
  library.poll(now);
  auto state = view.read(host.online(Origin::Apc),host.online(Origin::Sim));
  if (now - drawn >= 20000 || state.mode != current.mode) {
    current=state;
    drawn=now;
    library.paint(current);
  }
  screen.poll(oled, now, current);
}
#endif
std::atomic<unsigned> lastIn{}, resync{}, late{};
std::atomic<bool> priming{};
// Some computers stop requesting IN packets before closing the alternate
// setting. Stop feeding that queue after two missed host opportunities.
bool reading() {
  return streaming.load() && time_us_32() - lastIn.load() < 2200;
}
void haloInfo() {
  char line[270];
  auto k = answer.keys.load();
  snprintf(line, sizeof line,
           "enabled=%u bound=%u asks=%u accepted=%u on=%u off=%u "
           "cancel=%u faults=%u keys=%u,%u,%u,%u turn_frames=%u "
           "gates=%u voices=%u late=%u resync=%u usb=%u\r\n",
           answer.enabled.load(), answer.bound.load(), answer.asked.load(),
           answer.accepted.load(), answer.ons.load(), answer.offs.load(),
           answer.cancelled.load(), answer.faults.load(), k & 255,
           (k >> 8) & 255, (k >> 16) & 255, k >> 24, answer.turnFrames.load(),
           answer.held.load(), answer.sounding.load(), late.load(),
           resync.load(), unsigned(reading()));
  tud_cdc_write_str(line);
}
#else
bool reading() { return streaming.load(); }
#endif

void clearAudio() {
  PCM discard;
  while (queue_try_remove(&audio, &discard)) {
  }
}
void music() {
#if R101_SPEAKER
  if (!r97::init(r97::ClockPins::Verified))
    reset_usb_boot(0, 0);
#endif
  player.init();
  uint32_t due = time_us_32();
  unsigned steps = 0, maximum = 0, clipped = 0;
  while (true) {
    if (player.service())
      clearAudio();
#if R101_SPEAKER
    if (sink.armed()) {
      if (!sink.ready())
        continue; // Panic is serviced ahead of this wait.
      due = time_us_32();
    }
#endif
    const auto start = time_us_32();
    if (int32_t(start - due) < 0)
      continue;
    due += 1000;
    if (int32_t(start - due) >= 0) {
      ++gaps;
      due = start + 1000;
    }
    const auto epoch = sink.stamp().epoch;
    player.drain(host);
    const auto action = command.load();
    if (action) {
      r97::Ticket ticket{commandEpoch.load(), action == Play};
      if (sink.accepts(ticket)) {
#ifdef APC_R105
        if (action == HaloOn || action == HaloOff) {
          answer.enabled.store(action == HaloOn);
          if (action == HaloOn && !panel.m.seq.transport().playing) {
            panel.m.song.tempo = 120;
            panel.m.seq.tempo(120000);
          }
        }
#endif
        if (action == Show)
          player.start(ticket.epoch);
        if (action == Stop)
          player.finish(false);
        if (action == Play && !panel.m.seq.transport().playing &&
            (sink.armed() || sink.arm(ticket))) {
          panel.event(1, 144, 91, 127);
          panel.event(1, 128, 91, 0);
        }
      }
      command.store(None);
    }
    if (roleState.load() == Pending)
      roleState.store(panel.m.configure(nextRoles) ? Applied : Playing);
    PCM frame{};
    frame.epoch = epoch;
#ifdef APC_R105
    player.score();
    answer.before(panel.m);
    panel.m.render(frame.samples, block);
    answer.meters(panel.m);
#else
    player.render(frame.samples);
#endif
    int16_t mono[block];
    auto fold = r97::fold48(frame.samples, mono, 32767);
#ifdef APC_R135
    view.publish(player, answer, fold.peak,
                 player.bank ? r113::Bank::Flash : r113::Bank::Synth);
#endif
    if (fold.peak > maximum)
      peak.store(maximum = fold.peak);
    for (auto v : frame.samples)
      clipped += v == 32767 || v == -32767;
    clip.store(clipped);
    if (sink.accepts({epoch})) {
#if R101_SPEAKER
      if (sink.armed()) {
        // Link-test only. A subsequent operator clearance is required.
        for (auto &v : mono)
          v /= 1024;
        sink.push48(mono);
        starved.store(sink.stats().starved);
      }
#endif
      if (reading() && !queue_try_add(&audio, &frame)) {
        PCM discard;
        queue_try_remove(&audio, &discard);
        queue_try_add(&audio, &frame);
        ++overruns;
      }
    }
#ifndef APC_R105
    if (steps % 12 == 0)
      for (int i = 0; i < 55; i++)
        lights[i].store(panel.lamp(i));
#endif
    status.store(unsigned(panel.m.seq.transport().playing) |
                 (unsigned(panel.m.panic) << 1) |
                 (unsigned(player.showing) << 2) |
                 (unsigned(player.bank) << 3) | (unsigned(sink.armed()) << 4));
    cursor.store(player.cursor);
    shows.store(player.completed);
    lost.store(panel.m.drops);
    master.store(panel.m.song.master);
    attacks.store(panel.m.attacks.hits[1]);
    unsigned elapsed = time_us_32() - start;
#ifdef APC_R105
    if (elapsed >= 1000)
      ++late;
#endif
    if (elapsed > worst.load())
      worst.store(elapsed);
    heartbeat.store(++steps);
  }
}
#ifndef APC_R105
void buttons() {
  auto lamp = [](unsigned i) {
    unsigned v = lights[i].load();
    return v ? live::panelPacket(i, v) : r96::Packet{};
  };
  r96::physical.paint(host, Origin::Apc, lamp);
  r96::simulated.paint(host, Origin::Sim, lamp);
}
#endif
unsigned outputMask() {
  unsigned bits = 0;
  for (unsigned pin = 18; pin <= 21; ++pin)
    if (io_bank0_hw->io[pin].status & IO_BANK0_GPIO0_STATUS_OETOPAD_BITS)
      bits |= 1u << (pin - 18);
  return bits;
}
void info() {
  auto flags = status.load();
  char line[480];
  snprintf(
      line, sizeof line,
      "APC Live " APC_BUILD " host=%u speaker=%u audio_oe=%u sd=0 mk2=%u sim=%u bank=%s "
      "playing=%u panic=%u show=%u frame=%u takes=%u master=%u hits=%u "
      "render=%u max_us=%u gaps=%u drops=%u underruns=%u overruns=%u "
      "dma_starved=%u peak=%u rails=%u\r\n",
      unsigned(host.hosting()), unsigned(R101_SPEAKER), outputMask(),
      unsigned(host.online(Origin::Apc)), unsigned(host.online(Origin::Sim)),
      flags & 8 ? "flash" : "synth", flags & 1, (flags >> 1) & 1,
      (flags >> 2) & 1, cursor.load(), shows.load(), master.load(),
      attacks.load(), heartbeat.load(), worst.load(), gaps.load(), lost.load(),
      missed.load(), overruns.load(), starved.load(), peak.load(), clip.load());
  tud_cdc_write_str(line);
}
void serial() {
  static char cmd[72];
  static unsigned length = 0;
  static bool overflow = false;
  auto reply = roleState.load();
  if (reply == Applied || reply == Playing) {
    tud_cdc_write_str(reply == Applied ? "OK ROLES\r\n" : "ERR STOP\r\n");
    tud_cdc_write_flush();
    roleState.store(Idle);
  }
  while (tud_cdc_available()) {
    int c = tud_cdc_read_char();
    if (c < 0)
      break;
    if (c != '\r' && c != '\n') {
      if (length + 1 < sizeof cmd && c >= 32 && c <= 126)
        cmd[length++] = char(c);
      else
        overflow = true;
      continue;
    }
    cmd[length] = 0;
    length = 0;
    if (overflow) {
      overflow = false;
      tud_cdc_write_str("ERR LINE\r\n");
    } else if (!*cmd)
      continue;
    else if (!strcmp(cmd, "BOOTSEL")) {
      sink.panic();
      reset_usb_boot(0, 0);
    } else if (!strcmp(cmd, "REBOOT")) {
      sink.panic();
      watchdog_reboot(0, 0, 20);
      while (true)
        tight_loop_contents();
    } else if (!strcmp(cmd, "PANIC")) {
      sink.panic();
      tud_cdc_write_str("OK PANIC\r\n");
    } else if (!strcmp(cmd, "PORTS"))
      r96::report();
    else if (!strcmp(cmd, "INFO") || !strcmp(cmd, "STATS"))
      info();
#ifdef APC_R105
#ifdef APC_R135
    else if (!strcmp(cmd, "LIBRARY")) {
      char line[192];
      auto *it=library.current();
      snprintf(line,sizeof line,
          "fixture=1 active=%u bank=%u program=%u row=%u state=%u err=%u progress=%u "
          "reads=%u oled=%u faults=%u stale=%u\r\n",
          it ? it->id.source : 0u, it ? it->id.bank : 0u, it ? it->id.program : 0u,
          unsigned(library.loc().row), unsigned(library.state), unsigned(library.error), library.progress, reader.reads, screen.frames,
          screen.faults, library.stale);
      tud_cdc_write_str(line);
    }
#endif
    else if (!strcmp(cmd, "HALO"))
      haloInfo();
    else if (!strcmp(cmd, "HALO ON") || !strcmp(cmd, "HALO OFF")) {
      if (command.load())
        tud_cdc_write_str("ERR BUSY\r\n");
      else {
        commandEpoch.store(sink.stamp().epoch);
        command.store(!strcmp(cmd, "HALO ON") ? HaloOn : HaloOff);
        tud_cdc_write_str("QUEUED\r\n");
      }
    }
#endif
    else if (!strncmp(cmd, "ROLES ", 6)) {
      if (roleState.load() != Idle)
        tud_cdc_write_str("ERR BUSY\r\n");
      else if (!nextRoles.read(cmd))
        tud_cdc_write_str("ERR ROLES\r\n");
      else
        roleState.store(Pending);
    } else if (!strcmp(cmd, "SHOW") || !strcmp(cmd, "PLAY") ||
               !strcmp(cmd, "STOP")) {
      if (command.load())
        tud_cdc_write_str("ERR BUSY\r\n");
      else {
        commandEpoch.store(sink.stamp().epoch);
        command.store(!strcmp(cmd, "SHOW")   ? Show
                      : !strcmp(cmd, "PLAY") ? Play
                                             : Stop);
        tud_cdc_write_str("QUEUED\r\n");
      }
    } else
      tud_cdc_write_str("ERR CMD\r\n");
    tud_cdc_write_flush();
  }
}
} // namespace
extern "C" {
uint8_t const *tud_descriptor_device_cb() { return device_bytes; }
uint8_t const *tud_descriptor_configuration_cb(uint8_t) {
  return desc_fs_configuration;
}
uint16_t const *tud_descriptor_string_cb(uint8_t id, uint16_t) {
  static uint16_t chars[32];
  if (id >= sizeof(string_desc_arr) / sizeof(*string_desc_arr))
    return nullptr;
  char serial[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
  size_t n = 1;
  if (!id)
    chars[1] = 0x409;
  else {
    const char *s = string_desc_arr[id];
    if (id == 3) {
      pico_get_unique_board_id_string(serial, sizeof serial);
      s = serial;
    }
    n = strlen(s);
    for (size_t i = 0; i < n; ++i)
      chars[i + 1] = s[i];
  }
  chars[0] = (3 << 8) | (n * 2 + 2);
  return chars;
}
bool tud_audio_get_req_entity_cb(uint8_t port,
                                 tusb_control_request_t const *req) {
  ++clockReads;
  if ((req->wIndex >> 8) != MM_CLOCK)
    return false;
  uint32_t rate = 48000;
  uint8_t range[] = {1, 0, 128, 187, 0, 0, 128, 187, 0, 0, 0, 0, 0, 0},
          valid = 1;
  if (req->wValue == 0x100 && req->bRequest == 1)
    return tud_audio_buffer_and_schedule_control_xfer(port, req, &rate, 4);
  if (req->wValue == 0x100 && req->bRequest == 2)
    return tud_audio_buffer_and_schedule_control_xfer(port, req, range, 14);
  if (req->wValue == 0x200 && req->bRequest == 1)
    return tud_audio_buffer_and_schedule_control_xfer(port, req, &valid, 1);
  return false;
}
void tud_audio_feedback_params_cb(uint8_t, uint8_t,
                                  audio_feedback_params_t *params) {
  params->sample_freq = 48000;
  params->method = AUDIO_FEEDBACK_METHOD_DISABLED;
}
bool tud_audio_set_itf_cb(uint8_t, tusb_control_request_t const *req) {
  if (req->wIndex == MM_CAPTURE) {
    streaming.store(false);
    clearAudio();
    if (req->wValue) {
      PCM zero{};
      tud_audio_write(zero.samples, sizeof zero.samples);
#ifdef APC_R105
      priming = true; // Wait for the first real IN token before producing for USB.
#else
      streaming.store(true);
#endif
    }
  }
  if (req->wValue && req->wIndex == MM_PLAYBACK)
    tud_audio_n_fb_set(0, 48000 / 1000u << 16);
  return true;
}
bool tud_audio_tx_done_isr(uint8_t, uint16_t, uint8_t, uint8_t, uint8_t) {
  PCM frame{};
#ifdef APC_R105
  unsigned now = time_us_32();
  if (streaming.load() && now - lastIn.load() >= 2200) {
    ++resync;
    clearAudio();
    priming = true;
  }
  lastIn.store(now);
  streaming.store(true);
  if (priming.load() && queue_get_level(&audio) < 3) {
    tud_audio_write(frame.samples, sizeof frame.samples);
    return true;
  }
  priming = false;
#endif
  if (!queue_try_remove(&audio, &frame))
    ++missed;
  if (frame.epoch != sink.stamp().epoch)
    memset(frame.samples, 0, sizeof frame.samples);
  tud_audio_write(frame.samples, sizeof frame.samples);
  return true;
}
bool tud_audio_rx_done_isr(uint8_t, uint16_t, uint8_t, uint8_t, uint8_t) {
  byte discard[MM_MAX_PACKET];
  tud_audio_read(discard, sizeof discard);
  return true;
}
void tud_mount_cb() {
  host.detach(host.session(Origin::Pc));
  host.pc();
  pico_drive_mount();
}
void tud_umount_cb() {
  streaming.store(false);
  host.detach(host.session(Origin::Pc));
}
}
int main() {
  if (watchdog_enable_caused_reboot())
    reset_usb_boot(0, 0);
  watchdog_enable(4000, true);
#ifdef APC_R105
  linkBus.begin();
#ifdef APC_R135
  reader.init();
#endif
#else
  set_sys_clock_khz(120000, true);
#endif
#if R101_SPEAKER
  r97::holdLow();
#endif
  queue_init(&audio, sizeof(PCM), 6);
  host.observe = [](const r96::Event &e) { return ingress.observe(e); };
  host.disconnected = [](Origin o) { ingress.disconnect(o); };
  if (!host.begin(R101_HOST))
    reset_usb_boot(0, 0);
  alignas(16) static uint32_t music_stack[3072];
  multicore_launch_core1_with_stack(music, music_stack, sizeof music_stack);
  unsigned last = 0, flushed = 0;
#if R101_SPEAKER
  uint32_t started = 0;
#endif
  while (true) {
    r96::poll();
#ifdef APC_R105
    answer.wire.poll(linkBus);
#endif
    if (tud_mounted())
      serial();
#if R101_SPEAKER
    if (status.load() & 16) {
      if (!started)
        started = time_us_32();
      if (time_us_32() - started >= 1000000) {
        sink.panic();
        started = 0;
      }
    } else
      started = 0;
#endif
    unsigned epoch = sink.stamp().epoch;
    if (epoch != flushed) {
      if (streaming.load()) {
#ifdef APC_R105
        priming = true;
#endif
        tud_audio_clear_ep_in_ff();
      }
      flushed = epoch;
    }
    if (heartbeat.load() != last) {
      last = heartbeat.load();
#ifndef APC_R105
      buttons();
#endif
      watchdog_update();
    }
#ifdef APC_R135
    pollLibrary(time_us_32());
#endif
  }
}
