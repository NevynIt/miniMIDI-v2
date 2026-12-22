#include "rp.hpp"
#include "iso.h"
#ifdef R163_REPLAY
#include "fake.hpp"
#else
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/i2c.h"
#include "hardware/pio.h"
#include "hardware/watchdog.h"
#include "pico/bootrom.h"
#include "pico/stdlib.h"
#include "pio_usb.h"
#include "reader.h"
#include "tusb.h"
#endif
namespace r163 {
static Ports *owner;
static uint32_t epoch[CFG_TUH_DEVICE_MAX + 1]{};
static bool mounted[CFG_TUH_DEVICE_MAX + 1]{};
static uint32_t pendingClose;
static uint32_t mediaCount;
static const Byte *media;
struct Cable {
  Byte index, cable;
  static bool send(void *p, const Event &e) {
    auto &c = *static_cast<Cable *>(p);
    Byte data[4];
    if (!packet(c.cable, e, data))
      return false;
    return c.index == none ? tud_midi_packet_write(data)
                           : tuh_midi_packet_write(c.index, data);
  }
};
static Cable nativeMidi[] = {{none, 0}, {none, 1}}, hostMidi[ports]{};
// The player may split a block at any event. Transfer complete stereo packets.
struct Packetizer {
  int16_t samples[96]{};
  unsigned used{};
  Frame next{};
  template <class Sink>
  bool write(Frame f, unsigned n, const int16_t *in, Sink send) {
    if (used && f != next) {
      used = 0;
      return false;
    }
    next = f + n;
    while (n) {
      unsigned take = std::min(n, 48 - used);
      memcpy(samples + 2 * used, in, 4 * take);
      used += take;
      n -= take;
      in += 2 * take;
      if (used == 48) {
        used = 0;
        if (!send(samples))
          return false;
      }
    }
    return true;
  }
};
static Packetizer pc, external;
static void nativeReset(void *) {
  pc.used = 0;
  owner->sendPCM = owner->receivePCM = false;
  if (tud_audio_mounted()) {
    tud_audio_clear_ep_out_ff();
    tud_audio_clear_ep_in_ff();
  }
}
static bool pull(void *, Frame, unsigned n, int16_t *out) {
  if (!owner->inputAlt || !owner->receivePCM) {
    memset(out, 0, n * 4);
    return true;
  }
  return tud_audio_available() >= n * 4 && tud_audio_read(out, n * 4) == n * 4;
}
static bool push(void *, Frame f, unsigned n, const int16_t *in) {
  return !owner->outputAlt || !owner->sendPCM ||
         pc.write(f, n, in, [](const int16_t *s) {
           return tud_audio_write(s, 192) == 192;
         });
}
static void connect(bool live) {
  auto &p = *owner;
  auto &g = p.devices.graph;
  if (live == p.connected)
    return;
  p.connected = live;
  if (!live) {
    p.outputAlt = p.inputAlt = false;
    for (auto &t : p.native)
      if (t.generation) {
        g.detach(t, p.now);
        p.devices.report(t.key, p.now, Change::Detach);
        t = {};
      }
    return;
  }
  const Key keys[] = {p.ids.music, p.ids.panel, p.ids.fromPC, p.ids.toPC};
  const Byte caps[] = {Byte((p.ids.rawMusic ? Panel : Keys) | MidiOut),
                       Panel | MidiOut, Capture, Playback};
  for (unsigned i = 0; i < 4; i++) {
    if (!keys[i])
      continue;
    IO io{};
    if (i < 2)
      io = {nativeMidi + i, Cable::send};
    else {
      io.reset = nativeReset;
      if (i == 2)
        io.pull = pull;
      else
        io.push = push;
    }
    if (g.attach({keys[i], caps[i], Path::UsbDevice, 0x1630000}, io,
                 p.native[i]) != Code::Ok)
      ++p.errors;
    else
      p.devices.report(keys[i], p.now, Change::Attach);
  }
}
extern "C" void tud_mount_cb() { connect(true); }
extern "C" void tud_umount_cb() { connect(false); }
extern "C" void tud_suspend_cb(bool) { connect(false); }
extern "C" void tud_resume_cb() {
  if (tud_mounted())
    connect(true);
}
extern "C" bool tud_audio_set_itf_cb(uint8_t, const tusb_control_request_t *r) {
  bool active = r->wValue == 1;
  if (r->wIndex == 1) {
    owner->inputAlt = active;
    owner->receivePCM = false;
  }
  if (r->wIndex == 2) {
    pc.used = 0;
    owner->outputAlt = active;
    owner->sendPCM = false;
  }
  return r->wValue <= 1;
}
extern "C" bool tud_audio_set_itf_close_ep_cb(uint8_t,
                                              const tusb_control_request_t *r) {
  if (r->wIndex == 1)
    owner->inputAlt = owner->receivePCM = false;
  if (r->wIndex == 2)
    owner->outputAlt = owner->sendPCM = false;
  return true;
}
// Publish only a caller-owned immutable image. Never expose a live filesystem.
void Ports::snapshot(const Byte *image, uint32_t count) {
  mediaCount = image && count <= UINT32_MAX / 512 ? count : 0;
  media = image;
}
extern "C" bool tud_msc_test_unit_ready_cb(uint8_t) { return mediaCount != 0; }
extern "C" bool tud_msc_is_writable_cb(uint8_t) { return false; }
extern "C" void tud_msc_capacity_cb(uint8_t, uint32_t *n, uint16_t *b) {
  *n = mediaCount;
  *b = 512;
}
extern "C" void tud_msc_inquiry_cb(uint8_t, uint8_t *v, uint8_t *p,
                                   uint8_t *r) {
  memcpy(v, "miniMIDI", 8);
  memcpy(p, "Offline snapshot", 16);
  memcpy(r, "0163", 4);
}
extern "C" int32_t tud_msc_scsi_cb(uint8_t, const uint8_t *, void *, uint16_t) {
  return -1;
}
extern "C" int32_t tud_msc_write10_cb(uint8_t, uint32_t, uint32_t, uint8_t *,
                                      uint32_t) {
  return -1;
}
extern "C" int32_t tud_msc_read10_cb(uint8_t, uint32_t lba, uint32_t off,
                                     void *dest, uint32_t n) {
  if (lba >= mediaCount || off >= 512 || n > 512 - off)
    return -1;
  memcpy(dest, media + 512 * lba + off, n);
  return n;
}
extern "C" void r102_frame_done(uint32_t, uint32_t) {}
extern "C" bool
tuh_enum_descriptor_configuration_cb(uint8_t a, uint8_t,
                                     const tusb_desc_configuration_t *d) {
  if (!a || a > CFG_TUH_DEVICE_MAX)
    return true; // hub has a separate address range
  uint16_t vid, pid;
  tuh_bus_info_t bus{};
  if (!tuh_bus_info_get(a, &bus) || !tuh_vid_pid_get(a, &vid, &pid) ||
      d->wTotalLength > 1024)
    return false;
  auto path = bus.hub_addr ? 0x100u + bus.hub_port : 1u;
  if (epoch[a])
    owner->devices.detach(epoch[a], owner->now);
  epoch[a] = 0;
  auto code = owner->devices.attach(
      path, a, vid, pid, {reinterpret_cast<const Byte *>(d), d->wTotalLength},
      epoch[a]);
  if (code != Code::Ok)
    ++owner->errors;
  return code == Code::Ok;
}
extern "C" void tuh_mount_cb(uint8_t a) {
  if (a <= CFG_TUH_DEVICE_MAX)
    mounted[a] = true;
}
static void stopCard(void *) {
  external.used = 0;
  iso.muted = 1;
  iso.mode = 0;
  if (iso.addr)
    pendingClose = iso.addr;
}
extern "C" void tuh_umount_cb(uint8_t a) {
  if (!a || a > CFG_TUH_DEVICE_MAX)
    return;
  mounted[a] = false;
  if (iso.addr == a) {
    iso.mode = 0;
    iso.addr = 0;
    pendingClose = 0;
  }
  auto e = epoch[a];
  epoch[a] = 0;
  if (!e)
    return;
  if (owner->drive.epoch == e)
    owner->drive.clear();
  if (owner->devices.detach(e, owner->now) != Code::Ok)
    ++owner->errors;
  for (auto &r : owner->routes)
    if (r.epoch == e) {
      r.status = Code::Absent;
      r.epoch = 0;
    }
}
static bool speaker(void *, Frame f, unsigned n, const int16_t *in) {
  if (!iso.mode)
    return true;
  bool ok = external.write(f, n, in, [](const int16_t *s) {
    unsigned k = iso.produced;
    if (iso.muted || k - iso.consumed >= ringSize)
      return false;
    publish(k, s);
    return true;
  });
  if (!ok)
    stopCard(nullptr);
  return ok;
}
static bool diskDone(uint8_t a, const tuh_msc_complete_data_t *d) {
  auto &cache = owner->drive;
  if (a && a <= CFG_TUH_DEVICE_MAX && epoch[a] == cache.epoch)
    cache.done(d->user_arg,
               d->csw && d->csw->status == 0 && !d->csw->data_residue);
  return true;
}
static bool fromSector(void *p, bool write, uint32_t off, Byte *out,
                       unsigned n) {
  auto &c = *static_cast<Sector *>(p);
  return c.read(c.epoch, write, off, out, n);
}
Code Ports::prefetch(Key key, uint32_t lba) {
  if (lba > UINT32_MAX / 512)
    return Code::Invalid;
  if (key == ids.sd && sd.generation) {
    if (sendPCM || receivePCM || iso.mode || plan.used[LinkBus].pins)
      return Code::Busy;
    auto token = card.begin(sd.generation, lba);
    if (!token)
      return Code::Busy;
    if (!card.done(token, read_sd(lba, card.bytes))) {
      disable(Card);
      return Code::IO;
    }
    return Code::Ok;
  }
  auto s = devices.get(key);
  if (!s || !s->port.lease)
    return Code::Absent;
  auto &node = *devices.hub.find(s->endpoint.epoch);
  auto a = node.address;
  if (node.options[s->endpoint.option].kind != Kind::Storage ||
      !tuh_msc_mounted(a) || lba >= tuh_msc_get_block_count(a, 0))
    return Code::Invalid;
  auto token = drive.begin(node.epoch, lba);
  if (!token)
    return Code::Busy;
  if (tuh_msc_read10(a, 0, drive.bytes, lba, 1, diskDone, token))
    return Code::Ok;
  drive.done(token, false);
  return Code::IO;
}
static Code activate(Ports &p, Route &r) {
  auto &d = p.devices;
  Endpoint e;
  Code result = d.resolve(r.choice, e);
  if (result != Code::Ok)
    return result;
  auto &node = *d.hub.find(e.epoch);
  auto a = node.address;
  if (!mounted[a])
    return Code::Absent;
  auto &o = node.options[e.option];
  IO io{};
  if (o.midi()) {
    auto idx = tuh_midi_itf_get_index(a, o.itf);
    if (idx >= CFG_TUH_MIDI || !tuh_midi_mounted(idx))
      return Code::Unsupported;
    auto &c = hostMidi[&r - p.routes];
    c = {Byte(idx), o.cable};
    io = {&c, Cable::send};
  } else if (o.kind == Kind::Storage) {
    if (!tuh_msc_mounted(a) || tuh_msc_get_block_size(a, 0) != 512)
      return Code::Format;
    for (auto &other : p.routes)
      if (other.epoch && other.choice.kind == Kind::Storage)
        return Code::Full;
    io.user = &p.drive;
    io.file = fromSector;
  } else if (o.kind == Kind::AudioOut) {
    for (auto &other : p.routes)
      if (other.epoch && other.choice.kind == Kind::AudioOut)
        return Code::Full;
    io.push = speaker;
    io.reset = stopCard;
  }
  result = d.bind(r.choice, io);
  if (d.get(r.choice.key))
    r.epoch = e.epoch;
  if (result == Code::Ok)
    d.report(r.choice.key, p.now, Change::Attach);
  return result;
}
Code Ports::assign(Choice c) {
  if (!c.key)
    return Code::Invalid;
  for (auto &r : routes)
    if (r.choice.key == c.key)
      return Code::Conflict;
  for (auto &r : routes)
    if (!r.choice.key) {
      r.choice = c;
      return r.status = activate(*this, r);
    }
  return Code::Full;
}
Code Ports::forget(Key key) {
  if (key)
    for (auto &r : routes)
      if (r.choice.key == key) {
        auto result = r.epoch ? devices.close(key, now) : Code::Ok;
        if (result == Code::Stale || result == Code::Busy)
          return result;
        if (r.epoch && r.choice.kind == Kind::Storage)
          drive.clear();
        r = {};
        return result;
      }
  return Code::Absent;
}
// Standard SET_INTERFACE with read-back. Foreground only, outside graph
// callbacks.
static bool alt(Byte a, Byte value) {
  xfer_result_t status = XFER_RESULT_FAILED;
  if (!a || !tuh_mounted(a) ||
      !tuh_interface_set(a, 1, value, nullptr, uintptr_t(&status)) ||
      status != XFER_RESULT_SUCCESS)
    return false;
  tusb_control_request_t req{};
  req.bmRequestType = 0x81;
  req.bRequest = TUSB_REQ_GET_INTERFACE;
  req.wIndex = 1;
  req.wLength = 1;
  Byte got = 255;
  tuh_xfer_t x{};
  x.daddr = a;
  x.setup = &req;
  x.buffer = &got;
  return tuh_control_xfer(&x) && x.result == XFER_RESULT_SUCCESS &&
         got == value;
}
Code Ports::arm(Key key, unsigned ms) {
  auto s = devices.get(key);
  if (!s || !s->port.lease || !ms || ms > 16000)
    return Code::Invalid;
  auto *n = devices.hub.find(s->endpoint.epoch);
  if (!Discovery::stereo(*n, n->options[s->endpoint.option]))
    return Code::Unsupported;
  if (iso.addr || devices.graph.muted())
    return Code::Busy;
  auto a = n->address;
  auto e = n->epoch;
  if (!alt(a, 1) || epoch[a] != e) {
    if (epoch[a] == e)
      alt(a, 0);
    return Code::IO;
  }
  external.used = 0;
  memset((void *)&iso, 0, sizeof iso);
  iso.addr = a;
  iso.limit = ms + 4;
  iso.wait = 4;
  iso.start = 2;
  iso.lease = time_us_32() + 100000 + ms * 1000;
  iso.mode = 1;
  return Code::Ok;
}
void Ports::mute() {
  nativeReset(nullptr);
  stopCard(nullptr);
}
static uart_inst_t *uart() { return uart0; }
static Byte queue[256], head, tail;
static void serialReset(void *) {
  owner->decoder.reset();
  head = tail = 0;
}
static bool dinSend(void *, const Event &e) {
  Byte raw[] = {e.status, e.a, e.b};
  auto len = length(e.status);
  // Check free space without waiting for a UART character time.
  if (!len || len > Byte(tail - head - 1))
    return false;
  for (unsigned i = 0; i < len; i++)
    queue[head++] = raw[i];
  return true;
}
static i2c_inst_t *bus() { return R163_BOARD == 0 ? i2c0 : i2c1; }
bool Ports::i2c(Byte a, const Byte *tx, unsigned bytes, Byte *rx,
                unsigned read) {
  if (!plan.used[Control].pins || a < 8 || a >= 120 || bytes > 64 ||
      read > 64 || (!bytes && !read) || (bytes && !tx) || (read && !rx))
    return false;
  if (bytes &&
      i2c_write_timeout_us(bus(), a, tx, bytes, read != 0, 8000) != int(bytes))
    return false;
  return !read ||
         i2c_read_timeout_us(bus(), a, rx, read, false, 8000) == int(read);
}
bool Ports::start() {
  if (owner)
    return false;
  owner = this;
  tusb_rhport_init_t root{TUSB_ROLE_DEVICE, TUSB_SPEED_FULL};
  running = tusb_init(0, &root);
  return running;
}
Code Ports::enable(Service s) {
  if (!running)
    return Code::Absent;
  if (s != Host && s != Din && s != Control && s != Card)
    return Code::Unsupported;
  if (s == Card &&
      (sendPCM || receivePCM || iso.mode || plan.used[LinkBus].pins))
    return Code::Busy;
  auto result = plan.reserve(s);
  if (result != Code::Ok)
    return result;
  auto b = board[plan.id];
  if (s == Host) {
    // The host program needs the entire contiguous PIO instruction bank.
    pio_program_t all{};
    all.length = 16;
    all.origin = -1;
    bool free = pio_can_add_program_at_offset(pio0, &all, 0) &&
                pio_can_add_program_at_offset(pio0, &all, 16);
    for (unsigned j = 0; j < 4; j++)
      free &= !pio_sm_is_claimed(pio0, j);
    if (!free || dma_channel_is_claimed(7) ||
        clock_get_hz(clk_sys) != b.mhz * 1000000) {
      plan.release(s);
      return Code::Conflict;
    }
    pio_usb_configuration_t cfg = PIO_USB_DEFAULT_CONFIG;
    cfg.pin_dp = b.dp;
    cfg.tx_ch = 7;
    cfg.alarm_pool = alarm_pool_get_default();
    tusb_rhport_init_t root{TUSB_ROLE_HOST, TUSB_SPEED_FULL};
    init_packets();
    host = cfg.alarm_pool &&
           tuh_configure(1, TUH_CFGID_RPI_PIO_USB_CONFIGURATION, &cfg) &&
           tusb_init(1, &root);
    return host ? Code::Ok : Code::IO;
  }
  if (s == Control) {
    i2c_init(bus(), 100000);
    for (unsigned j = b.sda; j < b.sda + 2; j++) {
      gpio_set_function(j, GPIO_FUNC_I2C);
      gpio_pull_up(j);
    }
    return Code::Ok;
  }
  if (s == Din) {
    uart_init(uart(), 31250);
    gpio_set_function(b.tx, GPIO_FUNC_UART);
    gpio_set_function(b.tx + 1, GPIO_FUNC_UART);
    decoder.reset();
    IO io{};
    io.send = dinSend;
    io.reset = serialReset;
    result = devices.graph.attach(
        {ids.din, Keys | MidiOut, Path::Din, 0x1630100}, io, serial);
  }
  if (s == Card) {
    char buf[128];
    mount_sd(buf, sizeof buf);
    IO io{};
    io.user = &card;
    io.file = fromSector;
    result = sd_ready()
                 ? devices.graph.attach({ids.sd, Read, Path::Board}, io, sd)
                 : Code::IO;
  }
  if (result != Code::Ok)
    disable(s);
  return result;
}
Code Ports::disable(Service s) {
  if (s != Card && s != Control && s != Din)
    return Code::Unsupported;
  if (!plan.used[s].pins)
    return Code::Absent;
  auto &ticket = s == Card ? sd : serial;
  if (s != Control && ticket.generation) {
    auto result = devices.graph.detach(ticket, now);
    if (result == Code::Busy || result == Code::Stale)
      return result;
    ticket = {};
  }
  if (s == Control)
    i2c_deinit(bus());
  if (s == Din)
    uart_deinit(uart());
  if (s == Card) {
    card.clear();
    close_sd();
  }
  for (unsigned j = 0; j < NUM_BANK0_GPIOS; j++)
    if (plan.used[s].pins & pins(j, 1)) {
      gpio_init(j);
      gpio_disable_pulls(j);
    }
  plan.release(s);
  return Code::Ok;
}
void Ports::poll(Frame f) {
  if (!running || f < now) {
    ++errors;
    return;
  }
  now = f;
  tud_task_ext(0, false);
  if (connected && !tud_mounted())
    connect(false);
  if (inputAlt && !receivePCM)
    tud_audio_clear_ep_out_ff();
  Byte data[4];
  for (unsigned i = 0; i < 64 && connected && tud_midi_packet_read(data); i++) {
    Byte c = data[0] >> 4;
    if (c >= 2 || incoming(devices.graph, native[c], c, f, data) != Code::Ok)
      ++errors;
    if (c < 2 && native[c].generation)
      devices.report(native[c].key, f, Change::Input);
  }
  for (unsigned i = 0; i < 32 && serial.generation && uart_is_readable(uart());
       i++)
    if (decoder.feed(devices.graph, serial, f, uart_getc(uart())) != Code::Ok)
      ++errors;
  while (serial.generation && head != tail && uart_is_writable(uart()))
    uart_get_hw(uart())->dr = queue[tail++];
  if (!host)
    return;
  tuh_task_ext(0, false);
  if (iso.addr && (iso.expired || iso.muted || iso.dmaError))
    stopCard(nullptr);
  if (pendingClose) {
    Byte a = pendingClose;
    pendingClose = 0;
    iso.addr = 0;
    if (!alt(a, 0))
      ++errors;
  }
  for (auto &r : routes)
    if (r.choice.key && !r.epoch && r.status == Code::Absent)
      r.status = activate(*this, r);
  for (Byte i = 0; i < CFG_TUH_MIDI; i++) {
    if (!tuh_midi_mounted(i))
      continue;
    for (unsigned k = 0; k < 64 && tuh_midi_packet_read(i, data); k++)
      for (unsigned j = 0; j < ports; j++) {
        auto &r = routes[j];
        if (!r.epoch || hostMidi[j].index != i ||
            r.choice.cable != data[0] >> 4 ||
            (r.choice.kind != Kind::MidiIn && r.choice.kind != Kind::Panel))
          continue;
        auto *s = devices.get(r.choice.key);
        if (!s || devices.receive(s->port.lease, f, data) != Code::Ok)
          ++errors;
      }
    tuh_midi_write_flush(i);
  }
}
void Ports::reboot(bool rom) {
  mute();
  devices.graph.panic(now);
  if (rom)
    reset_usb_boot(0, 0);
  watchdog_reboot(0, 0, 10);
  for (;;)
    tight_loop_contents();
}
} // namespace r163
