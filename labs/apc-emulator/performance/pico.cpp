// Adapted from USB Descriptors R50, with the same PC and PIO host wiring.
// Core 0 owns USB. Core 1 alone edits music, renders, and writes explicit
// saves.
#include "hardware/clocks.h"
#include "hardware/flash.h"
#include "hardware/pio.h"
#include "hardware/watchdog.h"
#include "panel.hpp"
#include "pico/bootrom.h"
#include "pico/flash.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "pico/util/queue.h"
#define MM_INCLUDE_DESCRIPTORS
#include "line.hpp"
#include "pio_usb.h"
#include "profile.h"
#include "tusb.h"
#include <atomic>
void pico_drive_mount();
namespace {
using live::byte;
live::Panel panel;
constexpr int block = 48;
struct PCM {
  int16_t samples[2 * block];
};
struct Event {
  byte source, s, n, v;
};
queue_t events, audio;
std::atomic<unsigned> heartbeat{}, releases{}, overruns{}, lights[55]{};
// USB validates a complete setup record, then hands it to the musical owner.
enum Setup : unsigned { Idle, Pending, Applied, Playing };
std::atomic<unsigned> roleState{Idle};
live::DrumRoles nextRoles{};
unsigned missed = 0, clockReads = 0, rx = 0, tx = 0, drops = 0;
byte mk2 = 255, guest = 255;
unsigned sent[55]{};
static_assert(sizeof(live::Snapshot) <= FLASH_SECTOR_SIZE);
alignas(FLASH_SECTOR_SIZE) const byte storage[8][FLASH_SECTOR_SIZE]
    __attribute__((used, section(".flashdata.panel_files"))) = {{0xFF}};
alignas(4) byte staging[FLASH_SECTOR_SIZE];
struct Write {
  uint32_t offset;
};
void __not_in_flash_func(write_slot)(void *data) {
  auto off = static_cast<Write *>(data)->offset;
  flash_range_erase(off, FLASH_SECTOR_SIZE);
  flash_range_program(off, staging, FLASH_SECTOR_SIZE);
}
bool save(unsigned index) {
  if (index >= 8)
    return false;
  Write req{uint32_t(uintptr_t(storage[index]) - XIP_BASE)};
  if (req.offset % FLASH_SECTOR_SIZE ||
      req.offset > PICO_FLASH_SIZE_BYTES - FLASH_SECTOR_SIZE)
    return false;
  memset(staging, 255, sizeof staging);
  memcpy(staging, &panel.files[index], sizeof(live::Snapshot));
  if (flash_safe_execute(write_slot, &req, 250) != PICO_OK)
    return false;
  const volatile byte *p = storage[index];
  for (unsigned i = 0; i < sizeof staging; ++i)
    if (p[i] != staging[i])
      return false;
  return true;
}
#ifdef APC_R9_LINE
std::atomic<unsigned> lineCommand{};
std::atomic<bool> lineActive{};
#endif
void music() {
  if (!flash_safe_execute_core_init())
    while (1)
      tight_loop_contents();
  panel.init();
#ifdef APC_R9_LINE
  panel.lineAvailable = true;
#endif
  for (unsigned i = 0; i < 8; i++) {
    const volatile byte *src = storage[i];
    for (unsigned j = 0; j < sizeof(live::Snapshot); j++)
      reinterpret_cast<byte *>(&panel.files[i])[j] = src[j];
    if (!panel.files[i].restore())
      panel.files[i] = live::Snapshot{};
  }
  uint32_t due = time_us_32(), next = 0, loss = 0;
  int version = 0;
  unsigned steps = 0;
  while (true) {
#ifdef APC_R9_LINE
    if (unsigned cmd = lineCommand.load()) {
      panel.lineOn = cmd == 1;
      panel.armingLine = false;
      lineCommand.store(0);
    }
    if (panel.lineOn != lineActive.load()) {
      bool enable = panel.lineOn;
      if (enable)
        line::enable();
      else
        line::disable();
      lineActive.store(enable);
      due = time_us_32();
    }
    if (lineActive.load()) {
      if (!line::ready()) {
        tight_loop_contents();
        continue;
      }
      due = time_us_32();
    }
#endif
    if (int32_t(time_us_32() - due) < 0) {
      tight_loop_contents();
      continue;
    }
    due += 1000;
    if (int32_t(time_us_32() - due) > 2000) {
      overruns.store(overruns.load() + 1);
      due = time_us_32() + 1000;
    }
    Event e;
    for (int n = 0; n < 64 && queue_try_remove(&events, &e); n++)
      panel.event(e.source, e.s, e.n, e.v);
    if (releases.load() != loss) {
      loss = releases.load();
      panel.lost();
    }
    if (roleState.load() == Pending)
      roleState.store(panel.m.configure(nextRoles) ? Applied : Playing);
    if (version != panel.saveVersion) {
      version = panel.saveVersion;
      if (!save(panel.saveIndex)) {
        panel.m.panic = true;
        panel.stop();
      }
    }
    PCM frame;
    panel.m.render(frame.samples, block);
#ifdef APC_R9_LINE
    if (lineActive.load())
      line::push(frame.samples);
#endif
    if (!queue_try_add(&audio, &frame)) {
      PCM discard;
      queue_try_remove(&audio, &discard);
      queue_try_add(&audio, &frame);
    }
    if (steps >= next) {
      for (int i = 0; i < 55; i++)
        lights[i].store(panel.lamp(i));
      next = steps + 12;
    }
    heartbeat.store(++steps);
  }
}
void enqueue(byte kind, const byte *p) {
  Event e{kind, p[1], p[2], p[3]};
  if (!queue_try_add(&events, &e)) {
    ++drops;
    releases.store(releases.load() + 1);
  }
}
void buttons() {
  if (mk2 == 255)
    return;
  for (int i = 0; i < 55; i++) {
    unsigned value = lights[i].load();
    if (sent[i] == value || !value)
      continue;
    auto pkt = live::panelPacket(i, value);
    if (!tuh_midi_packet_write(mk2, pkt.data()))
      break;
    sent[i] = value;
    ++tx;
  }
  tuh_midi_write_flush(mk2);
}
void serial() {
  static char cmd[72];
  static unsigned length = 0;
  static bool overflow = false;
  auto roleReply = roleState.load();
  if (roleReply == Applied || roleReply == Playing) {
    tud_cdc_write_str(roleReply == Applied ? "OK ROLES\r\n" : "ERR STOP\r\n");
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
      if (!strncmp(cmd, "ROLES ", 6)) {
        tud_cdc_write_str("ERR ROLES\r\n");
        tud_cdc_write_flush();
      }
      continue;
    }
    if (!strncmp(cmd, "ROLES ", 6)) {
      if (roleState.load() != Idle)
        tud_cdc_write_str("ERR BUSY\r\n");
      else if (!nextRoles.read(cmd))
        tud_cdc_write_str("ERR ROLES\r\n");
      else
        roleState.store(Pending);
      tud_cdc_write_flush();
      continue;
    }
#ifdef APC_R9_LINE
    if (!strcmp(cmd, "LINE ON") || !strcmp(cmd, "LINE OFF")) {
      lineCommand.store(!strcmp(cmd, "LINE ON") ? 1 : 2);
      tud_cdc_write_str("OK\r\n");
      tud_cdc_write_flush();
    }
#endif
    if (!strcmp(cmd, "BOOTSEL"))
      reset_usb_boot(0, 0);
    if (!strcmp(cmd, "REBOOT"))
      watchdog_reboot(0, 0, 20);
    if (!strcmp(cmd, "PANIC")) {
      releases.store(releases.load() + 1);
      const byte packet[] = {0, 144, 81, 127};
      enqueue(1, packet);
      const byte off[] = {0, 128, 81, 0};
      enqueue(1, off);
    }
    if (!strcmp(cmd, "INFO") || !strcmp(cmd, "STATS")) {
      char line[180];
      snprintf(line, sizeof line,
               "APC Live mk2=%d guest=%d rx=%u tx=%u loss=%u render=%u gaps=%u "
               "underruns=%u\r\n",
               mk2 != 255, guest != 255, rx, tx, drops, heartbeat.load(),
               overruns.load(), missed);
      tud_cdc_write_str(line);
      tud_cdc_write_flush();
    }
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
  if (req->wValue && req->wIndex == MM_CAPTURE) {
    PCM zero{};
    tud_audio_write(&zero, sizeof zero);
  }
  if (req->wValue && req->wIndex == MM_PLAYBACK)
    tud_audio_n_fb_set(0, 48000 / 1000u << 16);
  return true;
}
bool tud_audio_tx_done_isr(uint8_t, uint16_t, uint8_t, uint8_t, uint8_t) {
  PCM frame{};
  if (!queue_try_remove(&audio, &frame))
    ++missed;
  tud_audio_write(&frame, sizeof frame);
  return true;
}
bool tud_audio_rx_done_isr(uint8_t, uint16_t, uint8_t, uint8_t, uint8_t) {
  byte discard[MM_MAX_PACKET];
  tud_audio_read(discard, sizeof discard);
  return true;
}
void tud_mount_cb() { pico_drive_mount(); }
void tud_umount_cb() { releases.store(releases.load() + 1); }
void tuh_midi_mount_cb(uint8_t idx, const tuh_midi_mount_cb_t *it) {
  uint16_t vid, pid;
  if (!tuh_vid_pid_get(it->daddr, &vid, &pid))
    return;
  if (vid == 0x09e8 && pid == 0x004e) {
    if (mk2 == 255 && it->rx_cable_count >= 2 && it->tx_cable_count >= 2) {
      mk2 = idx;
      memset(sent, 0, sizeof sent);
    }
  } else if (guest == 255 && it->rx_cable_count)
    guest = idx;
}
void tuh_midi_umount_cb(uint8_t idx) {
  if (idx == mk2 || idx == guest) {
    if (idx == mk2)
      mk2 = 255;
    else
      guest = 255;
    releases.store(releases.load() + 1);
  }
}
void tuh_midi_rx_cb(uint8_t idx, uint32_t) {
  byte pkt[4];
  while (tuh_midi_packet_read(idx, pkt)) {
    byte cable = pkt[0] >> 4;
    if (idx == mk2 && cable < 2) {
      enqueue(cable, pkt);
      ++rx;
    } else if (idx == guest && cable == 0)
      enqueue(2, pkt);
  }
}
}
int main() {
  if (watchdog_caused_reboot())
    reset_usb_boot(0, 0);
  watchdog_enable(4000, true);
  set_sys_clock_khz(120000, true);
  if (!flash_safe_execute_core_init())
    reset_usb_boot(0, 0);
  queue_init(&events, sizeof(Event), 128);
  queue_init(&audio, sizeof(PCM), 6);
  alignas(16) static uint32_t music_stack[3072];
  multicore_launch_core1_with_stack(music, music_stack, sizeof music_stack);
  tusb_rhport_init_t dev{TUSB_ROLE_DEVICE, TUSB_SPEED_FULL},
      host{TUSB_ROLE_HOST, TUSB_SPEED_FULL};
  pio_usb_configuration_t cfg = PIO_USB_DEFAULT_CONFIG;
  cfg.pin_dp = 16;
  cfg.tx_ch = 7;
  if (!tusb_init(0, &dev) ||
      !tuh_configure(1, TUH_CFGID_RPI_PIO_USB_CONFIGURATION, &cfg) ||
      !tusb_init(1, &host))
    reset_usb_boot(0, 0);
  uint32_t last = 0;
  while (true) {
    tud_task_ext(0, false);
    tuh_task_ext(0, false);
    if (tud_mounted()) {
      serial();
      byte pkt[4];
      constexpr byte sources[] = {3, 1, 0, 2};
      for (unsigned n = 0; n < 32 && tud_midi_packet_read(pkt); ++n)
        if (pkt[0] < 64)
          enqueue(sources[pkt[0] >> 4], pkt);
    }
    if (heartbeat.load() != last) {
      last = heartbeat.load();
      buttons();
      watchdog_update();
    }
  }
}
