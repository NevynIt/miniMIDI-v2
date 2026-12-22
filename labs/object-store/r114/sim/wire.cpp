// Memory DCD adapted from USB Descriptors R88, extended to drive the actual
// pinned BOT state machine, including CSWs, deferred I/O, stalls and resets.
// Live defines MM_INCLUDE_DESCRIPTORS before the first TinyUSB include.
#include "pico.cpp"

#include "device/dcd.h"
#include "simulated.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <fstream>
#include <string>
using Bytes = std::vector<uint8_t>;
namespace {
struct Transfer {
  uint8_t *p;
  uint16_t n;
  bool active;
};
Transfer xfer[256]{};
bool stalled[256]{};
unsigned opened[256]{}, tags, now_us;
constexpr int IN = 0x86, OUT = 6, MSC = 7;
void service() { service_usb(now_us); }
void done(int endpoint, unsigned n, bool pump = true) {
  auto t = xfer[endpoint];
  assert(t.active && n <= t.n);
  xfer[endpoint] = {};
  dcd_event_xfer_complete(0, endpoint, n, XFER_RESULT_SUCCESS, false);
  if (pump)
    service();
}
void send(int ep, const uint8_t *data, size_t n) {
  auto &t = xfer[ep];
  assert(t.active && !stalled[ep] && n <= t.n);
  std::memcpy(t.p, data, n);
  done(ep, n);
}
Bytes take(int ep) {
  auto t = xfer[ep];
  assert(t.active && t.n && !stalled[ep]);
  Bytes result(t.p, t.p + t.n);
  done(ep, t.n);
  return result;
}
void issue(uint8_t kind, uint8_t op, uint16_t value, uint16_t index,
           uint16_t len) {
  uint8_t packet[] = {kind,           op,
                      uint8_t(value), uint8_t(value >> 8),
                      uint8_t(index), uint8_t(index >> 8),
                      uint8_t(len),   uint8_t(len >> 8)};
  dcd_event_setup_received(0, packet, false);
}
Bytes finish_setup() {
  Bytes out;
  service();
  for (unsigned i = 0; i < 32; ++i) {
    unsigned ep = xfer[128].active ? 128 : 0;
    auto t = xfer[ep];
    assert(t.active);
    if (t.n)
      out.insert(out.end(), t.p, t.p + t.n);
    done(ep, t.n);
    if (!t.n)
      return out;
  }
  assert(false);
  return {};
}
Bytes setup(uint8_t kind, uint8_t op, uint16_t value, uint16_t index,
            uint16_t len) {
  issue(kind, op, value, index, len);
  return finish_setup();
}
void clear(int ep) {
  setup(2, 1, 0, ep, 0);
  assert(!stalled[ep]);
}
void reset_bus() {
  std::fill_n(xfer, 256, Transfer{});
  std::fill_n(opened, 256, 0u);
  std::fill_n(stalled, 256, false);
  dcd_event_bus_reset(0, TUSB_SPEED_FULL, false);
  service();
}
void configure() {
  auto desc = setup(128, 6, 0x100, 0, 18);
  assert(desc.size() == 18 && !memcmp(desc.data(), device_bytes, 18));
  auto cfg = setup(128, 6, 0x200, 0, 512);
  assert(cfg.size() == sizeof(desc_fs_configuration) &&
         !memcmp(cfg.data(), desc_fs_configuration, cfg.size()));
  setup(0, 9, 1, 0, 0);
  assert(tud_mounted() && std::count_if(opened, opened + 256, [](unsigned n) {
                            return n > 0;
                          }) == 10);
  for (int ep : {4, 132, 5, 133, OUT, IN})
    assert(opened[ep] == 64);
  assert(opened[129] == 196 && opened[2] == 196 && opened[130] == 4);
  // GET_MAX_LUN over EP0, not a call to the application callback.
  assert(setup(0xa1, 0xfe, 0, MSC, 1) == Bytes{1});
  setup(0x21, 0x22, 1, 3, 0);
  assert(tud_cdc_connected());
}
uint32_t be(const Bytes &v, size_t at) {
  assert(v.size() >= at + 4);
  return uint32_t(v[at]) << 24 | uint32_t(v[at + 1]) << 16 | v[at + 2] << 8 |
         v[at + 3];
}
void begin(uint8_t lun, uint8_t cmd, uint32_t length, uint32_t lba = 0,
           unsigned count = 0, bool in = true, uint8_t param = 0) {
  msc_cbw_t packet{};
  packet.signature = MSC_CBW_SIGNATURE;
  packet.tag = ++tags;
  packet.lun = lun;
  packet.cmd_len = cmd < 32 ? 6 : 10;
  packet.command[0] = cmd;
  packet.total_bytes = length;
  packet.dir = in ? 128 : 0;
  for (unsigned i = 0; i < 4; i++)
    packet.command[2 + i] = uint8_t(lba >> (24 - 8 * i));
  packet.command[7] = uint8_t(count >> 8);
  packet.command[8] = uint8_t(count);
  if (packet.cmd_len == 6)
    packet.command[4] = param ? param : uint8_t(length);
  send(OUT, reinterpret_cast<uint8_t *>(&packet), sizeof packet);
}
void status(bool ok = true, uint32_t residue = 0) {
  if (stalled[IN])
    clear(IN);
  auto bytes = take(IN);
  msc_csw_t packet{};
  assert(bytes.size() == sizeof packet);
  memcpy(&packet, bytes.data(), sizeof packet);
  assert(packet.signature == MSC_CSW_SIGNATURE && packet.tag == tags);
  assert(packet.status == (ok ? MSC_CSW_STATUS_PASSED : MSC_CSW_STATUS_FAILED));
  assert(packet.data_residue == residue);
  if (stalled[OUT])
    clear(OUT);
  assert(xfer[OUT].active && xfer[OUT].n == 31);
}
Bytes command(int lun, int cmd, unsigned n) {
  begin(lun, cmd, n);
  auto result = take(IN);
  assert(result.size() == n);
  status();
  return result;
}
void sense(int lun, int key, int asc) {
  auto v = command(lun, 3, 18);
  assert((v[2] & 15) == key && v[12] == asc);
}
void medium(uint8_t lun, bool ok) {
  begin(lun, 0, 0);
  status(ok);
  if (!ok)
    sense(lun, 2, 0x3a);
}
void load(uint8_t lun, bool insert, bool ok = true) {
  begin(lun, 0x1b, 0, 0, 0, false, insert ? 3 : 2);
  status(ok);
}
void protect(int lun) {
  assert(command(lun, 0x1a, 4)[2] & 0x80);
  begin(lun, 0x2a, 512, 0, 1, false);
  assert(stalled[OUT]);
  status(false, 512);
  sense(lun, 7, 0x27);
  // FORMAT UNIT, UNMAP, WRITE SAME, MODE SELECT. No device API for mutation.
  for (int op : {0x04, 0x42, 0x41, 0x15}) {
    begin(lun, op, 0, 0, 0, false);
    status(false);
    sense(lun, 5, 0x20);
  }
}
void finish_read() {
  for (int i = 0; !xfer[IN].active && i < 100; i++) {
    now_us += 100;
    r114::sim::step(now_us);
    service();
  }
  assert(xfer[IN].active && xfer[IN].n == 512);
}
Bytes read_blocks(int lun, uint32_t lba, unsigned blocks) {
  begin(lun, 0x28, blocks * 512, lba, blocks);
  Bytes v;
  for (unsigned i = 0; i < blocks; i++) {
    finish_read();
    auto data = take(IN);
    v.insert(v.end(), data.begin(), data.end());
  }
  status();
  return v;
}
Bytes bytes(const char *file) {
  std::ifstream f(file, std::ios::binary);
  assert(f.good());
  return Bytes(std::istreambuf_iterator<char>(f), {});
}
void volume(int lun, const char *src, const char *dst) {
  auto ref = bytes(src);
  unsigned sectors = ref.size() / 512;
  assert(sectors == (lun ? 832u : 768u));
  auto capacity = command(lun, 0x25, 8);
  assert(be(capacity, 0) == sectors - 1 && be(capacity, 4) == 512);
  auto fmt = command(lun, 0x23, 12);
  assert(be(fmt, 4) == sectors && fmt[10] == 2 && !fmt[11]);
  auto name = command(lun, 0x12, 36);
  assert(!memcmp(name.data() + 16,
                 lun ? "TEST IMAGE ONLY " : "Launcher flash  ", 16));
  protect(lun);
  std::ofstream out(dst, std::ios::binary);
  assert(out.good());
  for (unsigned pos = 0; pos < sectors; pos += 16) {
    auto v = read_blocks(lun, pos, 16);
    assert(!memcmp(v.data(), ref.data() + pos * 512, v.size()));
    out.write(reinterpret_cast<const char *>(v.data()), v.size());
  }
  for (unsigned i = 0; i < 128; i++) {
    unsigned pos = (i * 173 + 1) % sectors;
    auto v = read_blocks(lun, pos, 1);
    assert(!memcmp(v.data(), ref.data() + pos * 512, v.size()));
  }
  for (uint32_t pos : {sectors - 1, sectors, UINT32_MAX}) {
    begin(lun, 0x28, 1024, pos, 2);
    assert(stalled[IN]);
    status(false, 1024);
    sense(lun, 5, 0x21);
  }
  begin(lun, 0x28, 513, 0, 1);
  status(false, 513);
  sense(lun, 5, 0x24);
  assert(bytes(src) == ref);
  printf("LUN%d %u x 512 bytes, all sectors exact, 128 seeks, WP + 5 mutations "
         "rejected\n",
         lun, sectors);
}
} // namespace
extern "C" {
uint32_t tusb_time_millis_api() { return now_us / 1000; }
bool dcd_init(uint8_t, tusb_rhport_init_t const *) { return true; }
bool dcd_deinit(uint8_t) { return true; }
void dcd_int_handler(uint8_t) {}
void dcd_int_enable(uint8_t) {}
void dcd_int_disable(uint8_t) {}
void dcd_set_address(uint8_t, uint8_t) {}
void dcd_remote_wakeup(uint8_t) {}
void dcd_connect(uint8_t) {}
void dcd_disconnect(uint8_t) {}
void dcd_sof_enable(uint8_t, bool) {}
bool dcd_edpt_open(uint8_t, const tusb_desc_endpoint_t *e) {
  auto ep = e->bEndpointAddress;
  assert(!opened[ep]);
  opened[ep] = e->wMaxPacketSize;
  return true;
}
void dcd_edpt_close_all(uint8_t) {}
void dcd_edpt_clear_stall(uint8_t, uint8_t ep) { stalled[ep] = false; }
void dcd_edpt_stall(uint8_t, uint8_t ep) {
  stalled[ep] = true;
  xfer[ep] = {};
}
bool dcd_edpt_iso_alloc(uint8_t, uint8_t ep, uint16_t size) {
  assert(!opened[ep]);
  opened[ep] = size;
  return true;
}
bool dcd_edpt_iso_activate(uint8_t, const tusb_desc_endpoint_t *e) {
  return opened[e->bEndpointAddress] == e->wMaxPacketSize;
}
bool dcd_edpt_xfer(uint8_t, uint8_t ep, uint8_t *buf, uint16_t n, bool) {
  assert(!xfer[ep].active);
  xfer[ep] = {buf, n, true};
  return true;
}
}
namespace {
void ejects() {
  // Errors stay on their own LUN even if two checks precede REQUEST SENSE.
  load(1, false);
  begin(1, 0, 0);
  status(false);
  begin(0, 0x2a, 512, 0, 1, false);
  status(false, 512);
  sense(1, 2, 0x3a);
  sense(0, 7, 0x27);
  medium(0, true);
  assert(read_blocks(0, 0, 1)[510] == 0x55);
  load(1, true);
  load(0, false);
  medium(0, false);
  medium(1, true);
  assert(read_blocks(1, 1, 1)[255] == 255);
  load(0, true);
  begin(1, 0x1e, 0, 0, 0, false, 1);
  status();
  load(1, false, false);
  sense(1, 5, 0x53);
  begin(1, 0x1e, 0, 0, 0, false, 0);
  status();
  load(1, false);
  medium(1, false);
  load(1, true);
  begin(2, 0x12, 36);
  status(false, 36);
  sense(2, 5, 0x25);
  for (auto lun : {0, 1}) {
    medium(lun, true);
    begin(lun, 0x35, 0, 0, 0, false);
    status();
  }
  puts("Per-LUN eject, reload, prevent/allow, independent sense, unsupported "
       "LUN and cache sync passed");
}
void bot_reset(bool queued = false) {
  // BOT reset is a control transfer, followed by both clear-halt requests.
  issue(0x21, 0xff, 0, MSC, 0);
  if (queued) {
    uint8_t old[512];
    memset(old, 0xb7, sizeof old);
    auto token = r114::sim::work.token;
    r114::sim::cancel(nullptr, token);
    assert(r114::complete(token, old)); // queued behind the control event
  }
  finish_setup();
  assert(!xfer[IN].active);
  clear(IN);
  clear(OUT);
  assert(xfer[OUT].active);
}
void faults() {
  uint8_t old[512];
  memset(old, 0xe7, sizeof old);
  begin(1, 0x28, 512, 1, 1);
  auto previous = r114::sim::work.token;
  bot_reset();
  assert(!r114::sim::work.token);
  begin(1, 0x28, 512, 831, 1);
  assert(!r114::complete(previous, old));
  finish_read();
  assert(take(IN).front() == 7);
  status();
  begin(1, 0x28, 512, 1, 1);
  bot_reset(true);
  assert(read_blocks(0, 0, 1)[0] == 0xeb);

  begin(1, 0x28, 512, 32, 1);
  previous = r114::sim::work.token;
  reset_bus();
  configure();
  assert(!r114::complete(previous, old));
  medium(0, true);
  medium(1, true);
  begin(1, 0x28, 512, 0, 1);
  previous = r114::sim::work.token;
  dcd_event_bus_signal(0, DCD_EVENT_UNPLUGGED, false);
  service();
  assert(!tud_mounted() && !r114::complete(previous, old));
  reset_bus();
  configure();
  assert(read_blocks(1, 1, 1).front() == 0);

  now_us = UINT32_MAX - 400;
  begin(1, 0x28, 512, 1, 1);
  previous = r114::sim::work.token;
  now_us += r114::timeout_us - 1;
  service();
  assert(!xfer[IN].active && !stalled[IN]);
  ++now_us;
  service();
  service();
  status(false, 512);
  sense(1, 3, 0x11);
  assert(!r114::complete(previous, old));
  auto saved = read_blocks(0, 0, 1);
  assert(saved.size() == 512);

  begin(1, 0x28, 1024, 0, 2);
  finish_read();
  assert(take(IN)[510] == 0x55);
  previous = r114::sim::work.token;
  r114::sim::cancel(nullptr, previous);
  assert(r114::complete(previous, nullptr));
  service();
  status(false, 512);
  sense(1, 3, 0x11);
  assert(read_blocks(1, 1, 1)[2] == 2);
  begin(1, 0x28, 512, 3, 1);
  previous = r114::sim::work.token;
  r114::removed();
  service();
  status(false, 512);
  sense(1, 2, 0x3a);
  assert(!r114::complete(previous, old));
  medium(1, false);
  assert(read_blocks(0, 0, 1) == saved);
  reset_bus();
  assert(r114::bind(r114::sim::reader()));
  configure();
  // Successful completion queued, medium gone before the USB task runs.
  begin(1, 0x28, 512, 1, 1);
  previous = r114::sim::work.token;
  r114::sim::cancel(nullptr, previous);
  assert(r114::complete(previous, old));
  r114::removed();
  service();
  status(false, 512);
  sense(1, 2, 0x3a);
  assert(read_blocks(0, 0, 1) == saved);
  reset_bus();
  assert(r114::bind(r114::sim::reader()));
  configure();
  auto stats = r114::stats();
  assert(stats.stale == 5 && stats.timeouts == 1 && stats.cancelled == 5);
  printf("BOT + deferred reset, bus reset, unplug, wrap timeout, short read, "
         "removal, stale completions %u/5 refused\n",
         stats.stale);
}
void cdc(const char *text) {
  send(4, reinterpret_cast<const uint8_t *>(text), strlen(text));
}
void midi(uint8_t cable, uint8_t n, uint8_t v) {
  uint8_t packet[] = {uint8_t(cable * 16 + 9), 0x90, n, v};
  send(5, packet, 4);
}
void under_load() {
  // 200 ms of virtual card delay. No fake completion until the last frame.
  const auto first = now_us;
  begin(1, 0x28, 512, 1, 1);
  auto token = r114::sim::work.token;
  r114::sim::step(first);
  const auto messages = rx;
  unsigned sounding = 0;
  for (unsigned frame = 0; frame < 200; frame++) {
    now_us = first + frame * 1000;
    midi(0, 60, (frame & 1) ? 0 : 104);
    if (frame == 11) {
      cdc("INFO\n");
      auto msg = take(132);
      assert(std::string(msg.begin(), msg.end()).find("APC Live") == 0);
    }
    if (frame == 20) {
      cdc("xBOOTSEL\nREBOOTx\n");
      assert(!reboot_calls && !bootsel_calls);
      cdc("BOOT");
      cdc("SEL\nREBOOT\n");
      assert(reboot_calls == 1 && bootsel_calls == 1); // test sinks only
    }
    tick_music();
    PCM pcm;
    assert(queue_try_remove(&audio, &pcm));
    if (std::any_of(std::begin(pcm.samples), std::end(pcm.samples),
                    [](auto x) { return x; }))
      ++sounding;
    assert(r114::sim::work.token == token && !xfer[IN].active);
  }
  assert(rx == messages + 200 && !drops && sounding > 0);
  // Fill every event and PCM slot. Panic reaches the output gate on core 0
  // without waiting for a consumer or a USB receive queue slot.
  for (unsigned i = 0; i < 6; i++)
    tick_music();
  for (unsigned i = 0; i < 128; i++)
    midi(1, 91, 127);
  assert(events.data.size() == 128 && audio.data.size() == 6);
  auto before = gate.generation.load();
  cdc("PANIC\n");
  assert(!gate.accepts(before) && gate.generation.load() == before + 1);
  for (auto &v : audio.data) {
    PCM frame;
    memcpy(&frame, v.data(), sizeof frame);
    assert(!gate.accepts(frame.epoch));
  }
  tick_music();
  tick_music();
  midi(1, 93, 127);
  tick_music();
  assert(panel.m.panic);
  midi(1, 91, 127);
  tick_music();
  assert(!panel.m.panic);
  midi(1, 98, 127);
  midi(1, 81, 127);
  assert(!gate.accepts(gate.generation.load()));
  tick_music();
  assert(panel.m.panic);
  PCM last{};
  while (queue_try_remove(&audio, &last)) {
  }
  for (auto sample : last.samples)
    assert(sample == 0);
  assert(r114::sim::work.token == token && drops == 0);
  now_us = first + 200000;
  r114::sim::step(now_us);
  service();
  finish_read();
  assert(take(IN).front() == 0);
  status();
  printf("200 ms virtual SD wait, 200 MIDI events, %u nonzero blocks, zero "
         "drops, INFO and simulated BOOTSEL/REBOOT passed\n",
         sounding);
  puts("PANIC bypassed 128 queued events + 6 PCM blocks, Record blocked, fresh "
       "Play and Shift+Stop passed");
}
} // namespace
int main() {
  panel.init();
  queue_init(&events, sizeof(Event), 128);
  queue_init(&audio, sizeof(PCM), 6);
  tusb_rhport_init_t dev{TUSB_ROLE_DEVICE, TUSB_SPEED_FULL};
  assert(tusb_init(0, &dev));
  reset_bus();
  configure();
  medium(0, true);
  medium(1, false);
  begin(1, 0x25, 8);
  status(false, 8);
  sense(1, 2, 0x3a);
  begin(1, 0x28, 512, 0, 1);
  status(false, 512);
  sense(1, 2, 0x3a);
  load(1, true, false);
  sense(1, 2, 0x3a);
  assert(!r114::bind(r114::sim::reader()));
  puts("A1 FE 00 00 07 00 01 00 -> 01 on EP0, 10 endpoint directions, absent "
       "LUN1 = 02/3A/00");
  reset_bus();
  assert(r114::bind(r114::sim::reader()));
  configure();
  volume(0, "drive_image.img", "flash-read.img");
  volume(1, "simcard.img", "sd-read.img");
  ejects();
  faults();
  under_load();
}
