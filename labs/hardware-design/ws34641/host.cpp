#include <initializer_list>
// WS34641. Only core 0 touches USB. Core 1 executes the Firmware Designer
// MM2 group from its own aligned SRAM allocation, never the USB stack's heap.
#include "boot.hpp"
#include "hardware/watchdog.h"
#include "host/hcd.h"
#include "pc.hpp"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "pico/util/queue.h"
#include "speaker.hpp"
#include "status.hpp"

namespace {
using namespace standalone;
using mm::u32;
using mm::word;
alignas(2048) Byte image[65536];
alignas(2048) Byte panelImage[65536];
mm::Frame frame, panel;
mm::Entry controller;
const Byte *binding;
Byte apc, tracks, generic, held[40], counter;
uint16_t tempo, physical[128], virtualKeys[128];
struct Performance : AudioPacket {
  Byte message[128];
};

mm::Entry entry;
queue_t commands, packets;
constexpr Byte absent = 255;
Byte source = absent, cables[2], programs, registers, inserts, knob, outputs;
u32 session = 1, lastInput, lastAudioError;
void resetInput() { __atomic_store_n(&session, session + 1, __ATOMIC_RELEASE); }
u32 crc(u32 sum, const Byte *p, u32 n) {
  while (n--) {
    sum ^= *p++;
    for (int i = 0; i < 8; i++)
      sum = (sum >> 1) ^ ((0u - (sum & 1u)) & 0xedb88320u);
  }
  return sum;
}
int call(u32 op, int key = 0, int value = 0) {
  frame.op = op;
  frame.command = key;
  frame.value = value;
  frame.result = 0;
  return entry(&frame);
}
unsigned cursor = 32;
bool panelSetup();
bool restart() {
  frame = {};
  frame.version = mm::abi;
  frame.format = mm::Q15;
  frame.params[0] = 50;
  cursor = 32;
  memset(physical, 0, sizeof physical);
  memset(virtualKeys, 0, sizeof virtualKeys);
  return !call(mm::Init) && !call(mm::Service) && (!apc || panelSetup());
}
} // namespace

static bool install(const mm::Boot &b, Byte *memory, mm::Entry &fn) {
  const auto *tail = b.group + b.size - 24;
  const auto size = word(tail + 20), count = word(tail + 8) >> 16,
             origin = word(tail + 12), pc = word(tail + 16);
  if (word(tail + 4) != mm::abi || tail[9] != mm::Q15 || origin != b.address ||
      size > b.size - 24 || size + 2 * count + 24 != b.size || !(pc & 1) ||
      pc >= size)
    return false;
  memcpy(memory, b.group, size);
  u32 next = 0;
  for (unsigned i = 0; i < count; ++i) {
    const auto *fix = b.group + size + 2 * i;
    unsigned off = fix[0] + 256u * fix[1];
    if (off < next || off + 4 > size || (off & 3))
      return false;
    auto value = word(memory + off);
    if (value < origin || value > origin + size)
      return false;
    u32 relocated = reinterpret_cast<u32>(memory) + value - origin;
    memcpy(memory + off, &relocated, 4);
    next = off + 4;
  }
  __dsb();
  __isb();
  fn = reinterpret_cast<mm::Entry>(memory + pc);
  return true;
}

// The first mount is a checked binding, not a series of diagnostic notes.
// Rebase only the absolute references identified by the MM2 linker.
extern "C" __attribute__((noinline)) bool openRack() {
  mm::Boot b{};
  if (!mm::parseBoot(b, reinterpret_cast<const Byte *>(XIP_BASE + 0x20000),
                     PICO_FLASH_SIZE_BYTES - 0x20000, 2, crc) ||
      b.media || b.count || b.mount[0] < 16 || b.mount[1] ||
      word(b.files) != 0x314b504d)
    return false;
  cables[0] = b.files[4];
  cables[1] = b.files[5];
  programs = b.files[6];
  registers = b.files[7];
  inserts = b.files[8];
  knob = b.files[9];
  outputs = b.files[10];
  if (!cables[0] || cables[0] > 64 || cables[1] > 64 || programs > 64 ||
      registers > 16 || inserts > 8 || (outputs != 1 && outputs != 2))
    return false;
  apc = b.files[11];
  tracks = b.files[12];
  generic = b.files[13];
  tempo = b.files[14] + 256 * b.files[15];
  if (apc > 64 || tracks > 64 || generic > 64 || tempo < 30 || tempo > 300 ||
      b.mount[0] != 16 + 16 * (programs + inserts))
    return false;
  binding = b.files + 16;
  if (!install(b, image, entry))
    return false;
  if (apc) {
    mm::Boot panelBoot{};
    if (!mm::parseBoot(panelBoot,
                       reinterpret_cast<const Byte *>(XIP_BASE + 0x40000),
                       PICO_FLASH_SIZE_BYTES - 0x40000, 2, crc) ||
        !install(panelBoot, panelImage, controller))
      return false;
  }
  return restart();
}

static bool remoteEvent(const Byte *m);
static bool mergeKeys(const Byte *m, bool remote) {
  const auto kind = m[1] & 240;
  auto *keys = remote ? virtualKeys : physical;
  auto *other = remote ? physical : virtualKeys;
  if (kind == 176 && (m[2] == 120 || m[2] == 123)) {
    const auto mask = 1u << (m[1] & 15);
    for (unsigned n = 0; n < 128; n++)
      if (keys[n] & mask) {
        Byte off[] = {0, Byte(128 | (m[1] & 15)), Byte(n), 0};
        if (!mergeKeys(off, remote))
          return false;
      }
    return true;
  }
  if (kind == 128 || kind == 144) {
    auto mask = 1u << (m[1] & 15);
    if (kind == 144 && m[3])
      keys[m[2]] |= mask;
    else {
      keys[m[2]] &= ~mask;
      if (other[m[2]] & mask)
        return true;
    }
  }
  for (auto port : cables)
    if (port && call(mm::Command, (port << 16) | (m[1] << 8) | m[2], m[3]))
      return false;
  return true;
}
// Feed every selected MPK input. The rack enforces per-channel filters.
// Program changes use the same commands as the wizard's Solo/Layer panel.
extern "C" __attribute__((noinline)) bool rackMidi(const uint8_t *m) {
  auto kind = m[1] & 240;
  if (m[2] > 127 || m[3] > 127)
    return true;
  const bool pcKeys = m[0] == 130;
  if ((m[0] & 128) && !pcKeys)
    return remoteEvent(m);
  if (!pcKeys && (m[0] >> 4))
    return true;
  if (kind == 192 && programs && m[2] < programs)
    return !call(mm::Command, 0x5a020000, 0) &&
           !call(mm::Command, 0x5a000000, m[2]);
  if (kind != 128 && kind != 144 && kind != 176)
    return true;
  if (kind == 176 && knob != 255 && m[2] >= knob) {
    unsigned k = m[2] - knob;
    if (k < registers && k < 2) {
      int id = k == 0 ? 1 + m[3] * programs / 128 : m[3] * (programs + 1) / 128;
      if (call(mm::Command, 0x5a050000 + k, id))
        return false;
    } else if (k >= 2 && k < 2 + inserts) {
      if (call(mm::Command, 0x5a040010))
        return false;
      auto fx = static_cast<unsigned>(frame.result) & 255;
      if (((fx >> (k - 2)) & 1) != (m[3] >= 64)) {
        if (call(mm::Command, 0x5a060000, 1) ||
            call(mm::Command, 0x5a010000, k - 2))
          return false;
      }
    }
  }
  return mergeKeys(m, pcKeys);
}

namespace {
bool instrument(unsigned op, int code = 0, int value = 0) {
  panel.op = op;
  panel.command = code;
  panel.value = value;
  if (controller(&panel))
    return false;
  if (op == mm::Process)
    ++panel.block;
  return true;
}
bool tap(int n) {
  return instrument(mm::Command, 0x19000 | n, 127) &&
         instrument(mm::Command, 0x18000 | n, 0);
}
bool panelSetup() {
  panel = {};
  panel.version = mm::abi;
  panel.format = mm::Q15;
  memset(held, 0, sizeof held);
  // Same external MIDI Out 1 setup as usb/session.js surfaceProgram.
  if (!instrument(mm::Init) || !instrument(mm::Service) ||
      !instrument(mm::Command, 0x415043, 1) || panel.result != 0x41504331 ||
      !instrument(mm::Process))
    return false;
  if (!tap(65) || !tap(24) || !tap(0) || !tap(64) || !tap(25) || !tap(66))
    return false;
  auto *m = panel.midi[0].notes;
  int delta = tempo - (m[53] + 256 * m[54]);
  while (delta) {
    int n = delta > 63 ? 63 : delta < -63 ? -63 : delta;
    if (!instrument(mm::Command, 0x1b037, (128 + n) % 128))
      return false;
    delta -= n;
  }
  return tap(64) && instrument(mm::Process);
}
int pad(int n, int value) {
  auto *m = panel.midi[0].notes;
  if (m[40] || m[55] || !(registers || inserts))
    return 0;
  int view = (m[41] ? 16 : 0) | (m[42] & 15);
  if (call(mm::Command, 0x5a030000 | (view << 8) | n, value))
    return 0;
  return frame.result;
}
bool panelBlock() {
  if (!instrument(mm::Process))
    return false;
  for (int n = 0; n < 40; n++) {
    Byte v =
        (panel.midi[1].notes[n + 36] & 1) ? panel.audio[3].bytes[n + 36] : 0;
    if (v == held[n])
      continue;
    held[n] = v;
    if (call(mm::Command, (apc << 16) | (v ? 0x9000 : 0x8000) | n, v))
      return false;
  }
  return true;
}
void feedback(Performance &p) {
  auto *d = p.message;
  memset(d, 0, 128);
  memcpy(d, "MMR1", 4);
  d[4] = counter++;
  d[5] = (apc ? 1 : 0) | (tracks ? 2 : 0) | (generic ? 4 : 0) | 8;
  if (apc) {
    unsigned first = (d[4] & 15) * 8;
    memcpy(d + 8, panel.midi[0].notes + first, 8);
    if (first < 40)
      for (unsigned j = 0; j < 8; j++) {
        int lamp = pad(first + j, 0);
        if (lamp)
          d[8 + j] = lamp & 255;
      }
    static Byte next;
    unsigned n = next;
    next = (next + 1) % 40;
    d[7] = n;
    int id = pad(n, 0) >> 8;
    if (id) {
      d[7] |= 128;
      if (id <= programs)
        memcpy(d + 16, binding + 16 * (id - 1), 16);
      else if (id >= 65 && id < 65 + inserts)
        memcpy(d + 16, binding + 16 * (programs + id - 65), 16);
      else if (id >= 81 && id <= 85) {
        const char *names[] = {"Solo", "Layer", "Prev bank", "Next bank",
                               "Chain"};
        memcpy(d + 16, names[id - 81], strlen(names[id - 81]));
      }
    }
  }
  for (unsigned i = 0; i < 48; i++) {
    int v = (int(p.pcm[2 * i]) + p.pcm[2 * i + 1]) / 2;
    d[32 + 2 * i] = v;
    d[33 + 2 * i] = v >> 8;
  }
}
} // namespace
static bool remoteEvent(const Byte *m) {
  auto bus = m[0] & 127, kind = m[1] & 240;
  if (bus == 15)
    return call(mm::Stop) == 0 && restart();
  if (bus == 14) {
    if (apc) {
      tap(81);
      if (!panelBlock())
        return false;
    }
    for (int k = 0; k < 128; k++)
      for (int ch = 0; ch < 16; ch++)
        if (virtualKeys[k] & (1 << ch)) {
          Byte off[4] = {0, Byte(128 + ch), Byte(k), 0};
          mergeKeys(off, true);
        }
    for (Byte c : {tracks, generic})
      if (c)
        for (int ch = 0; ch < 16; ch++)
          call(mm::Command, (c << 16) | ((176 + ch) << 8) | 123, 0);
    return true;
  }
  if (kind != 128 && kind != 144 && kind != 176)
    return true;
  if (bus < 2 && apc) {
    if (bus == 1 && m[2] < 40 && kind != 176 &&
        pad(m[2], kind == 144 ? m[3] : 0))
      return true;
    instrument(mm::Command, (bus << 16) | (m[1] << 8) | m[2], m[3]);
  } else if (bus == 3 || bus == 4) {
    int port = bus == 3 ? tracks : generic;
    if (port)
      call(mm::Command, (port << 16) | (m[1] << 8) | m[2], m[3]);
  }
  return true;
}
extern "C" __attribute__((noinline)) bool renderPacket(Performance *p) {
  for (int i = 0; i < 48; ++i) {
    if (cursor == 32) {
      if ((apc && !panelBlock()) || call(mm::Process))
        return false;
      frame.block++;
      cursor = 0;
    }
    memcpy(p->pcm + 2 * i, frame.audio[1].bytes + 2 * cursor, 2);
    memcpy(p->pcm + 2 * i + 1,
           frame.audio[outputs == 2 ? 3 : 1].bytes + 2 * cursor, 2);
    ++cursor;
  }
  feedback(*p);
  return true;
}
namespace {
void runRack() {
  if (!openRack())
    return;
  u32 generation = 0;
  for (;;) {
    auto latest = __atomic_load_n(&session, __ATOMIC_ACQUIRE);
    if (latest != generation) {
      if (call(mm::Stop) || !restart())
        return;
      generation = latest;
    }
    Event e;
    for (int i = 0; i < 32 && queue_try_remove(&commands, &e); i++)
      if (e.generation == generation && !rackMidi(e.midi))
        return;
    Performance p;
    p.generation = generation;
    if (!renderPacket(&p))
      return;
    queue_add_blocking(&packets, &p);
  }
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
  if (source == absent && it->rx_cable_count) {
    resetInput();
    source = idx;
  }
}
void tuh_midi_umount_cb(uint8_t idx) {
  if (source == idx) {
    source = absent;
    resetInput();
  }
}
void tuh_midi_rx_cb(uint8_t idx, uint32_t) {
  Event e{};
  while (tuh_midi_packet_read(idx, e.midi)) {
    if (idx != source || (e.midi[0] >> 4))
      continue;
    e.generation = session;
    if (!queue_try_add(&commands, &e))
      resetInput();
    lastInput = time_us_32();
  }
}
__attribute__((noinline)) unsigned dispatchPacket(const Performance *p,
                                                  u32 now) {
  static u32 failures;
  output.send(p && p->generation == session ? p : nullptr, now);
  if (output.errors + output.missed != failures || !p)
    lastAudioError = now;
  failures = output.errors + output.missed;
  bool fault =
      output.fault(now) || (lastAudioError && now - lastAudioError < 2400000);
  return source == absent ? 2 : fault ? 4 : output.active() ? 0 : 3;
}
}

// CDC stays optional. A slow computer may lose monitor packets, never hold
// the USB card or the audio core waiting for the browser.
namespace {
bool connected;
void remote(const Byte *msg) {
  Event e{session, {msg[0], msg[1], msg[2], msg[3]}};
  if (!queue_try_add(&commands, &e))
    resetInput();
}
extern "C" __attribute__((noinline)) void servicePC() {
  pio_usb_device_task();
  tud_task_ext(0, false);
  static Byte msg[4], pos = 0;
  static u32 seen;
  bool online = tud_cdc_connected();
  if (connected && (!online || time_us_32() - seen > 4000000)) {
    const Byte release[4] = {142, 176, 123, 0};
    remote(release);
    connected = false;
    pos = 0;
  }
  if (!online) {
    pos = 0;
    return;
  }
  for (int n = 0; n < 64 && tud_cdc_available(); ++n) {
    auto v = tud_cdc_read_char();
    if (v < 0)
      break;
    if (!pos && v != 0xf5)
      continue;
    if (!pos) {
      pos = 1;
      continue;
    }
    if (pos == 1 && v > 15) {
      pos = 0;
      continue;
    }
    msg[pos - 1] = v;
    if (++pos == 5) {
      pos = 0;
      if (msg[1] < 128 || msg[2] > 127 || msg[3] > 127)
        continue;
      if (msg[0] == 13 && msg[1] == 0xfe) {
        connected = true;
        seen = time_us_32();
        continue;
      }
      if (!connected)
        continue;
      msg[0] |= 128;
      remote(msg);
    }
  }
}
} // namespace
int main() {
  set_sys_clock_khz(144000, true);
  tusb_rhport_init_t device{TUSB_ROLE_DEVICE, TUSB_SPEED_FULL};
  if (!tusb_init(1, &device))
    return 1;
  watchdog_enable(4000, true);
  beginLight();
  queue_init(&commands, sizeof(Event), 128);
  queue_init(&packets, sizeof(Performance), 4);
  alignas(32) static uint32_t musicStack[4096];
  multicore_launch_core1_with_stack(runRack, musicStack, sizeof musicStack);
  tusb_rhport_init_t host{TUSB_ROLE_HOST, TUSB_SPEED_FULL};
  if (!tusb_init(0, &host))
    return 1;
  u32 lastFrame = ~0u, lastTick = 0, healthy = time_us_32();
  Performance current{};
  for (;;) {
    tuh_task_ext(0, false);
    servicePC();
    const auto now = time_us_32(), usbFrame = hcd_frame_number(0) & 2047u;
    if (usbFrame == lastFrame &&
        now - lastTick < (output.active() ? 2500u : 1000u))
      continue;
    lastFrame = usbFrame;
    lastTick = now;
    bool got = queue_try_remove(&packets, &current);
    if (got)
      healthy = now;
    if (now - healthy < 1000000)
      watchdog_update();
    unsigned flashes = dispatchPacket(got ? &current : nullptr, now);
    if (connected && got && current.generation == session &&
        tud_cdc_write_available() >= 128) {
      current.message[6] = (source != absent ? 1 : 0) |
                           (output.active() ? 2 : 0) | (flashes == 4 ? 4 : 0);
      tud_cdc_write(current.message, 128);
      tud_cdc_write_flush();
    }
    statusLight(now, flashes, lastInput && now - lastInput < 100000);
  }
}
