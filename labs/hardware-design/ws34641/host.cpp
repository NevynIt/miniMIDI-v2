#include <initializer_list>
// WS34641 and RP2040-PiZero. Only core 0 touches USB. Core 1 runs the linked
// rack and optional APC program from one shared processor allocation.
#include "hardware/watchdog.h"
#include "host/hcd.h"
#include "pc.hpp"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "pico/util/queue.h"
#include "ports.hpp"
#include "shared.hpp"
#include "speaker.hpp"
#include "status.hpp"
#if PICO_RP2040
#ifdef MM_CARD
#include "media-disk.hpp"
#endif
#include "check.hpp"
#endif

namespace {
using namespace standalone;
#ifdef WS_PIO_HOST
constexpr Byte hostPort = 1;
#else
constexpr Byte hostPort = 0;
#endif
using mm::u32;
using mm::word;
// The build checks that the linked runtime, stacks and heap fit below the rack.
constexpr u32 chip = piZero ? 1 : 2;
alignas(2048) Byte arena[(piZero ? 264 - 108 : 520 - 104) * 1024];
mm::Frame frame, panel;
mm::Entry controller;
const Byte *binding;
#if PICO_RP2040 && !PICO_NO_FLASH
#define MM_RESIDENT 1
Byte captions[16 * (64 + 8)];
// A single replaceable MM2S group. The USB owner cannot reuse the arena until
// the music owner has acknowledged Stop at the next packet boundary.
enum Run : u32 { Idle, Playing, Parking };
u32 running;
Run runState() { return Run(__atomic_load_n(&running, __ATOMIC_ACQUIRE)); }
void setState(Run s) { __atomic_store_n(&running, s, __ATOMIC_RELEASE); }
#endif
Byte apc, tracks, generic, micro, pads, held[40], counter;
uint16_t tempo;
struct Performance : AudioPacket {
  Byte message[128];
};

mm::Entry entry;
queue_t commands, packets;
constexpr Byte absent = 255;
Byte cables[2], programs, registers, inserts, outputs;
u32 session = 1, lastInput, lastAudioError;
void resetInput() {
  __atomic_store_n(&session, (session + 1) & 0x00ffffff, __ATOMIC_RELEASE);
}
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
  bridge::reset();
  frame = {};
  frame.version = mm::abi;
  frame.format = mm::Q15;
  frame.params[0] = 50;
#ifdef MM_CARD
  frame.reserved = reinterpret_cast<u32>(media::base);
#endif
  cursor = 32;
  owners::used = 0;
  return !call(mm::Init) && !call(mm::Service) && (!apc || panelSetup());
}
} // namespace

// The first mount is a checked binding, not a series of diagnostic notes.
// Rebase only the absolute references identified by the MM2 linker.
static bool loadRack(const Byte *record, u32 capacity) {
  mm::Boot b{};
  if (!mm::parseBoot(b, record, capacity, chip, crc, sizeof arena) || b.media ||
      b.count || b.mount[0] < 16 || word(b.files) != 0x314b504d)
    return false;
#ifdef MM_CARD
  Byte manifest[1041];
  if (b.mount[1] > sizeof manifest)
    return false;
  memcpy(manifest, b.files + b.mount[0], b.mount[1]);
  const u32 other = word(b.group + b.size - 44);
#else
  if (b.mount[1])
    return false;
#endif
  cables[0] = b.files[4];
  cables[1] = b.files[5];
  programs = b.files[6];
  registers = b.files[7];
  inserts = b.files[8];
  outputs = b.files[10] & 15;
  if ((b.files[10] >> 4) > bridge::notes)
    return false;
  bridge::mode = bridge::Mode(b.files[10] >> 4);
  if (!cables[0] || cables[0] > 64 || cables[1] > 64 || programs > 64 ||
      registers > 16 || inserts > 8 || (outputs != 1 && outputs != 2))
    return false;
  apc = b.files[11];
  tracks = b.files[12];
  generic = b.files[13];
  tempo = b.files[14] + 256 * b.files[15];
  const unsigned end = 16 + 16 * (programs + inserts);
  if (b.mount[0] != end + 4 || b.files[9] != 255)
    return false;
  micro = b.files[end];
  pads = b.files[end + 1];
  ports::primary = b.files[end + 2];
  ports::roles = (apc ? 3 : 0) | (ports::primary == 2 ? 4 : 0) |
                 (tracks ? 8 : 0) | (generic ? 16 : 0) | (micro ? 32 : 0) |
                 (pads ? 64 : 0);
  if (apc > 64 || tracks > 64 || generic > 64 || tempo < 30 || tempo > 300 ||
      micro > 64 || pads > 64 || ports::primary >= 7 ||
      !(ports::roles & (1u << ports::primary)) || b.files[end + 3])
    return false;
#if MM_RESIDENT
  memcpy(captions, b.files + 16, end - 16);
  binding = captions;
#else
  binding = b.files + 16;
#endif
  if (!mm::loadShared(b, arena, sizeof arena, apc != 0, entry, controller,
                      chip))
    return false;
#ifdef MM_CARD
  if (!media::load(manifest, b.mount[1], arena + sizeof arena - other, other,
                   b.mount[1] && media::start()))
    return false;
#endif
  return true;
}

extern "C" __attribute__((noinline)) bool openRack() {
  return loadRack(reinterpret_cast<const Byte *>(XIP_BASE + 0x20000),
                  PICO_FLASH_SIZE_BYTES - 0x20000);
}
#if MM_RESIDENT
#include "resident.hpp"
#endif
static bool remoteEvent(const Byte *m);
// Only MIDI commands can publish MM2 results. Panel queries and program
// switches use the same result field for unrelated return values.
static bool midiCommand(Byte port, Byte status, Byte n, Byte v, uint32_t &out) {
  if (call(mm::Command, (port << 16) | (status << 8) | n, v))
    return false;
  if (bridge::mode == bridge::events && frame.result && !out)
    out = frame.result;
  return true;
}
static bool singlePort(Byte port, Byte status, Byte n, Byte v) {
  uint32_t out = 0;
  if (!midiCommand(port, status, n, v, out))
    return false;
  bridge::publish(port == apc      ? bridge::panel
                  : port == tracks ? bridge::tracks
                  : port == micro  ? bridge::micro
                  : port == pads   ? bridge::pads
                                   : bridge::generic,
                  out);
  return true;
}
static bool mergeKeys(const Byte *m) {
  // The keyboard and pad split can both accept a clock or the same channel.
  // Emit the one physical event once, after the compiled channel checks.
  uint32_t out = 0;
  for (auto port : cables)
    if (port && !midiCommand(port, m[1], m[2], m[3], out))
      return false;
  bridge::publish(bridge::keys, out);
  return true;
}
// Feed every selected MPK input. The rack enforces per-channel filters.
// Program changes use the same commands as the wizard's Solo/Layer panel.
static bool deliver(Byte bus, Byte status, Byte key, Byte value) {
  Byte m[] = {Byte(128 + bus), status, key, value};
  auto kind = status & 240;
  if (bus != 2)
    return remoteEvent(m);
  if (kind != 128 && kind != 144 && kind != 176) {
    if (bridge::mode == bridge::events &&
        (kind == 160 || kind == 192 || kind == 208 || kind == 224 ||
         m[1] == 242 || m[1] == 248 || m[1] == 250 || m[1] == 251 ||
         m[1] == 252) &&
        !mergeKeys(m))
      return false;
  }
  if (kind == 192 && programs && m[2] < programs)
    return !call(mm::Command, 0x5a020000, 0) &&
           !call(mm::Command, 0x5a000000, m[2]);
  if (kind != 128 && kind != 144 && kind != 176)
    return true;
  return mergeKeys(m);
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
    if (!singlePort(apc, v ? 0x90 : 0x80, n, v))
      return false;
  }
  return true;
}
void feedback(Performance &p) {
  auto *d = p.message;
  memset(d, 0, 128);
  memcpy(d, "MMR1", 4);
  d[4] = counter++;
  d[5] = (apc ? 1 : 0) | (tracks ? 2 : 0) | (generic ? 4 : 0) |
         (ports::primary == 2 ? 8 : 0);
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
      else if (id >= 81 && id <= 89) {
        const char *names[] = {"Solo",      "Layer",   "Prev bank",
                               "Next bank", "Chain",   "Layer 1",
                               "Layer 2",   "Layer 3", "Layer 4"};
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
    for (Byte id = 128; id < 135; ++id)
      if (!owners::route(id, 0, 0, 0, 0, deliver))
        return false;
    return true;
  }
  if (bus < 2 && apc) {
    if (kind != 128 && kind != 144 && kind != 176)
      return true;
    if (bus == 1 && m[2] < 40 && kind != 176 &&
        pad(m[2], kind == 144 ? m[3] : 0))
      return true;
    if (kind == 176 && !singlePort(apc, m[1], m[2], m[3]))
      return false;
    instrument(mm::Command, (bus << 16) | (m[1] << 8) | m[2], m[3]);
  } else if (bus >= 3 && bus <= 6) {
    if (kind != 128 && kind != 144 && kind != 176 &&
        !(bridge::mode == bridge::events &&
          (kind == 160 || kind == 192 || kind == 208 || kind == 224 ||
           m[1] == 242 || m[1] == 248 || m[1] == 250 || m[1] == 251 ||
           m[1] == 252)))
      return true;
    int port = bus == 3 ? tracks : bus == 4 ? generic : bus == 5 ? micro : pads;
    if (port)
      return singlePort(port, m[1], m[2], m[3]);
  }
  return true;
}
extern "C" __attribute__((noinline)) bool renderPacket(Performance *p) {
  for (int i = 0; i < 48; ++i) {
    if (cursor == 32) {
      if ((apc && !panelBlock()) || call(mm::Process))
        return false;
      bridge::window(frame.midi[0].notes);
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
bool rackMidi(const Event &e) {
  const auto *m = e.midi;
  if (m[2] > 127 || m[3] > 127)
    return true;
  const Byte id = e.generation >> 24;
  if (m[0] >= 14)
    return deliver(m[0], m[1], m[2], m[3]);
  return owners::route(id, m[0], m[1], m[2], m[3], deliver);
}
void runRack() {
  u32 generation = 0;
  for (;;) {
#if MM_RESIDENT
    if (runState() != Playing) {
      if (runState() == Parking) {
        if (generation)
          call(mm::Stop);
        generation = 0;
        setState(Idle);
      }
      tight_loop_contents();
      continue;
    }
#endif
    auto latest = __atomic_load_n(&session, __ATOMIC_ACQUIRE);
    if (latest != generation) {
      if ((generation && call(mm::Stop)) || !restart())
        return;
      generation = latest;
    }
    Event e;
    for (int i = 0; i < 32 && queue_try_remove(&commands, &e); i++)
      if ((e.generation & 0x00ffffff) == generation && !rackMidi(e))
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
  if (!PICO_NO_FLASH && cfg->wTotalLength <= CFG_TUH_ENUMERATION_BUFSIZE)
    output.descriptor(a, reinterpret_cast<const Byte *>(cfg),
                      cfg->wTotalLength);
  return true;
}
void tuh_mount_cb(uint8_t a) {
  if (!PICO_NO_FLASH)
    output.mount(a);
}
void tuh_umount_cb(uint8_t a) {
  if (!PICO_NO_FLASH)
    output.unplug(a);
}
// The high byte identifies a sender. The low 24 bits invalidate queued
// commands after overrun. Mounting a second keyboard never restarts the rack.
static void enqueue(Byte id, Byte role, Byte status, Byte key, Byte value) {
  if (PICO_NO_FLASH)
    return;
#if MM_RESIDENT
  if (runState() != Playing)
    return;
#endif
  Event event{session | (u32(id) << 24), {role, status, key, value}};
  if (!queue_try_add(&commands, &event))
    resetInput();
}
void tuh_midi_mount_cb(uint8_t idx, const tuh_midi_mount_cb_t *it) {
  ports::mount(idx, *it);
}
void tuh_midi_umount_cb(uint8_t idx) {
  auto &port = ports::list[idx];
  for (Byte c = 0; c < port.rx; ++c)
    enqueue(16 * idx + c, port.role[c], 0, 0, 0);
  ports::unmount(idx);
}
void tuh_midi_rx_cb(uint8_t idx, uint32_t) {
  Byte m[4];
  auto &port = ports::list[idx];
  while (tuh_midi_packet_read(idx, m)) {
    const Byte cable = m[0] >> 4;
    if (cable >= port.rx)
      continue;
#if PICO_RP2040
    if ((m[0] & 15) == 9 && (m[1] & 240) == 144 && m[3]) {
      port.notes++;
      port.note = m[2];
      port.channel = 1 + (m[1] & 15);
    }
#endif
    bridge::tap(idx, m);
    if (port.role[cable] == ports::muted ||
        ((m[0] & 15) < 8 && (m[0] & 15) != 3) || m[1] < 128)
      continue;
    enqueue(16 * idx + cable, port.role[cable], m[1], m[2], m[3]);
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
  return !ports::any() ? 2 : fault ? 4 : output.active() ? 0 : 3;
}
}

// CDC stays optional. A slow computer may lose monitor packets, never hold
// the USB card or the audio core waiting for the browser.
namespace {
bool connected;
void remote(const Byte *msg) {
  const Byte bus = msg[0] & 127;
  if (bus == 11 || bus == 12) {
    const Byte idx = msg[2] >> 4, c = msg[2] & 15, value = msg[3];
    if (idx >= ports::count)
      return;
    auto &p = ports::list[idx];
    if ((msg[1] & 127) != p.version)
      return;
    if (bus == 11) {
      if (c < p.rx || c < p.tx)
        bridge::selectCable(idx, c);
    } else if (c < p.rx && value <= 7 && p.role[c] != value &&
               (value == ports::muted || (ports::roles & (1u << value)))) {
      enqueue(msg[2], p.role[c], 0, 0, 0);
      p.role[c] = value;
    }
    return;
  }
  enqueue(bus | 128, bus, msg[1], msg[2], msg[3]);
}
extern "C" __attribute__((noinline)) void servicePC() {
#ifndef WS_PIO_HOST
  pio_usb_device_task();
#endif
  tud_task_ext(0, false);
#ifdef MM_NATIVE_ONLY
  // The USB-only profile uses the computer as its physical keyboard.
  static bool attached;
  const bool active = tud_midi_mounted() && !tud_suspended();
  if (attached && !active)
    enqueue(127, ports::primary, 0, 0, 0);
  attached = active;
  Byte packet[4];
  for (int n = 0; active && n < 32 && tud_midi_packet_read(packet); ++n)
    if ((packet[0] & 15) >= 8 && packet[1] >= 128)
      enqueue(127, ports::primary, packet[1], packet[2], packet[3]);
#endif
  bridge::service();
  static Byte msg[4], pos = 0;
  static u32 seen;
  bool online = tud_cdc_connected();
  if (connected && (!online || time_us_32() - seen > 4000000)) {
    const Byte release[4] = {142, 176, 123, 0};
    remote(release);
    connected = false;
    pos = 0;
  }
#if MM_RESIDENT
  resident::poll(online);
#endif
  if (!online) {
    pos = 0;
    return;
  }
  for (int n = 0; n < 64 && tud_cdc_available(); ++n) {
    auto v = tud_cdc_read_char();
    if (v < 0)
      break;
    if (!pos && v != 0xf5) {
#if PICO_RP2040
      if (!connected) {
#if MM_RESIDENT
        resident::input(v);
#else
        check::input(v);
#endif
      }
#endif
      continue;
    }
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
static void pump(bool inCard) {
  static u32 lastFrame = ~0u, lastTick = 0, healthy;
  static Performance current{};
#ifndef MM_NATIVE_ONLY
  tuh_task_ext(0, false);
#endif
  if (inCard)
    tud_task_ext(0, false);
  else
    servicePC();
#if MM_RESIDENT
  if (runState() != Playing) {
    while (queue_try_remove(&packets, &current)) {
    }
    healthy = time_us_32();
    watchdog_update();
    return;
  }
#endif
  const auto now = time_us_32();
#ifdef MM_NATIVE_ONLY
  if (now - lastTick < 1000u)
    return;
  const auto usbFrame = lastFrame + 1;
#else
  const auto usbFrame = hcd_frame_number(hostPort) & 2047u;
#endif
  // With no DAC, a 1 ms timeout races the next SOF and can consume two
  // packets in one interval. Keep a fallback for an idle host controller.
  if (usbFrame == lastFrame &&
      now - lastTick < (output.active() || ports::any() ? 2500u : 1000u))
    return;
  lastFrame = usbFrame;
  // Drain any completion queued by a PIO SOF during device servicing.
#ifndef MM_NATIVE_ONLY
  if (hostPort)
    tuh_task_ext(0, false);
#endif
  lastTick = now;
  bool got = queue_try_remove(&packets, &current);
  if (got)
    healthy = now;
  if (now - healthy < 1000000)
    watchdog_update();
  unsigned flashes = dispatchPacket(got ? &current : nullptr, now);
#if PICO_RP2040 && !PICO_NO_FLASH
  capturePC(got && current.generation == session ? current.pcm : nullptr);
#endif
  if (connected && got && current.generation == session &&
      tud_cdc_write_available() >= 128) {
    ports::describeUSB(current.message);
    current.message[6] = (ports::any() ? 1 : 0) | (output.active() ? 2 : 0) |
                         (flashes == 4 ? 4 : 0) | (bridge::mode << 3) |
                         (bridge::destination != absent ? 32 : 0) |
                         (bridge::overflow ? 64 : 0);
    tud_cdc_write(current.message, 128);
    tud_cdc_write_flush();
  }
  if (!piZero)
    statusLight(now, flashes, lastInput && now - lastInput < 100000);
}
#ifdef MM_CARD
extern "C" __attribute__((noinline)) void serviceSamples() { media::service(); }
#endif
int main() {
  set_sys_clock_khz(144000, true);
  // Bring up the resident USB profile with the startup rack, if present.
#if MM_RESIDENT
  resident::boot();
#else
  if (!PICO_NO_FLASH && !openRack())
    return 1;
#endif
  tusb_rhport_init_t device{TUSB_ROLE_DEVICE, TUSB_SPEED_FULL};
  if (!tusb_init(1 - hostPort, &device))
    return 1;
#if PICO_NO_FLASH
  tusb_rhport_init_t probeHost{TUSB_ROLE_HOST, TUSB_SPEED_FULL};
  if (!tusb_init(hostPort, &probeHost))
    return 1;
  for (;;) {
    tuh_task_ext(0, false);
    servicePC();
  }
#endif
  watchdog_enable(4000, true);
  if (!piZero)
    beginLight();
  queue_init(&commands, sizeof(Event), 128);
  queue_init(&packets, sizeof(Performance), 4);
  alignas(32) static uint32_t musicStack[4096];
  multicore_launch_core1_with_stack(runRack, musicStack, sizeof musicStack);
#ifndef MM_NATIVE_ONLY
  tusb_rhport_init_t host{TUSB_ROLE_HOST, TUSB_SPEED_FULL};
  if (!tusb_init(hostPort, &host))
    return 1;
#endif
#ifdef MM_CARD
  media::cooperate = []() { pump(true); };
#endif
  for (;;) {
    pump(false);
#ifdef MM_CARD
    if (runState() == Playing)
      serviceSamples();
#endif
  }
}
