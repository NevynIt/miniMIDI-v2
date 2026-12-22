#define R163_REPLAY 1
#include "peer.hpp"
#include "project.hpp"
#include "rp.cpp"
#include "snapshot.hpp"
#include <cstdio>
using namespace r163;
struct Fixture {
  const char *name;
  uint16_t vid, pid;
  unsigned hz;
  const char *source;
  bridge::Bytes config;
};
#include "captures.inc"
static std::vector<Event> notes;
static unsigned panels, losses;
static bool music(void *, Byte c, const Event &e) {
  assert(c == 1);
  notes.push_back(e);
  return true;
}
static Graph graph({nullptr, music,
                    [](void *, Key, const Event &) {
                      ++panels;
                      return true;
                    },
                    [](void *, Key, Frame) { ++losses; }});
static Ports io(graph);
static auto &d = io.devices;
static uint32_t mount(int a, int port, unsigned index) {
  auto &f = fixtures[index];
  fake::hubPort[a] = port;
  fake::vid[a] = f.vid;
  fake::pid[a] = f.pid;
  alignas(4) Byte bytes[1024]{};
  memcpy(bytes, f.config.data(), f.config.size());
  assert(tuh_enum_descriptor_configuration_cb(
      a, 0, reinterpret_cast<tusb_desc_configuration_t *>(bytes)));
  tuh_mount_cb(a);
  return epoch[a];
}
static Choice selectPort(Key k, uint32_t e, Kind kind) {
  auto n = d.hub.find(e);
  assert(n);
  for (Byte i = 0; i < n->count; i++)
    if (n->options[i].kind == kind)
      return d.save(k, {e, i});
  assert(false);
  return {};
}
static void checkProfile() {
  constexpr auto b = Board(R163_BOARD);
  auto info = board[b];
  assert(capacity(b).admit(1, 1) == Code::Memory);
  assert(capacity(b, 8 << 20).admit(1, 8 << 20) ==
         (b == WeAct ? Code::Ok : Code::Memory));
  assert(capacity(b).admit(300000, 0) ==
         (b == WeAct ? Code::Ok : Code::Memory));
  Image img{b, 0x10000000, 120000, true};
  assert(fits(b, img));
  img.standalone = false;
  assert(!fits(b, img));
  img.standalone = true;
  img.base += 65536;
  assert(!fits(b, img));
  img.base -= 65536;
  img.bytes = 17 << 20;
  assert(!fits(b, img));
  img.bytes = 120000;
  img.target = b == PiZero ? Zero : PiZero;
  assert(!fits(b, img));
  assert(io.start());
  fake::free = false;
  assert(io.enable(Host) == Code::Conflict && !io.plan.used[Host].pins);
  fake::free = true;
  if (b == PiZero) {
    assert(io.plan.reserve(LinkBus) == Code::Ok);
    assert(io.enable(Card) == Code::Busy);
    assert(io.enable(Host) == Code::Conflict && io.plan.conflict == LinkBus);
    io.plan.release(LinkBus);
    assert(io.plan.reserve(Hat, {pins(19, 3) | pins(6, 1)}) ==
           Code::Unsupported);
    assert(io.plan.reserve(Aux, {pins(19, 3) | pins(6, 1)}) == Code::Ok);
    assert(io.plan.reserve(Aux, {pins(2)}) == Code::Conflict);
    assert(io.enable(Card) == Code::Conflict &&
           io.enable(Host) == Code::Conflict);
    io.plan.release(Aux);
    assert(io.plan.reserve(Hat, {pins(4) | pins(8, 8), 0, 0, 2}) == Code::Ok);
    assert(io.plan.reserve(LinkBus) == Code::Conflict &&
           io.enable(Control) == Code::Conflict);
    assert(io.enable(Card) == Code::Ok && io.disable(Card) == Code::Ok);
    io.plan.release(Hat);
  }
  assert(io.enable(Host) == Code::Ok && fake::dp == info.dp && fake::dma == 7);
  assert(io.enable(Host) == Code::Conflict);
  assert(io.plan.reserve(Aux, {pins(info.dp)}) == Code::Conflict);
  assert(io.enable(Control) == Code::Ok);
  Byte v = 0;
  assert(io.i2c(0x20, nullptr, 0, &v, 1) && v == 42);
  assert(io.disable(Control) == Code::Ok);
  assert(io.enable(Din) == Code::Ok);
  printf("%s %uMHz D+%u UART%u SD%u memory, update bounds, allocation OK\n",
         info.name, info.mhz, info.dp, info.tx, info.sck);
}
static void testMidi() {
  tud_mount_cb();
  auto a = mount(1, 3, 2);
  auto keys = selectPort(11, a, Kind::MidiIn),
       panel = selectPort(12, a, Kind::Panel);
  assert(io.assign(keys) == Code::Ok && io.assign(panel) == Code::Ok);
  assert(io.assign(keys) == Code::Conflict);
  auto lease = d.get(11)->port.lease;
  fake::rx[0] = {{9, 144, 63, 100}, {25, 144, 40, 120}, {11, 176, 64, 127}};
  fake::rx[4] = {{9, 144, 64, 100}};
  io.poll(100);
  assert(panels == 1 && graph.held() == 2 && notes.size() == 3);
  assert(graph.feedback(d.get(12)->port.ticket, {100, 144, 41, 20}) ==
         Code::Ok);
  assert(fake::tx[0].back()[0] == 25);
  tuh_umount_cb(1);
  assert(graph.held() == 1 && losses == 1 && notes.size() == 5);
  assert(notes[3].a == 63 && notes[3].status == 128 && notes[4].a == 64 &&
         !notes[4].b);
  Byte stale[] = {9, 144, 63, 127};
  assert(d.receive(lease, 101, stale) == Code::Stale);
  auto other = mount(1, 4, 2);
  io.poll(101);
  assert(!d.get(11));
  auto back = mount(2, 3, 2);
  auto loose = keys;
  loose.path = 0;
  Endpoint e;
  assert(d.resolve(loose, e) == Code::Conflict && !e.epoch);
  assert(d.resolve(keys, e) == Code::Ok && e.epoch == back && back != a &&
         other != a);
  io.poll(102);
  assert(d.get(11) && d.get(11)->port.lease != lease);
  fake::rx[1] = {{9, 144, 61, 80}};
  io.poll(103);
  assert(graph.held() == 2 && notes.back().time == 103);
  tuh_umount_cb(2);
  tuh_umount_cb(1);
  tud_umount_cb();
  assert(!graph.held() && losses == 3);
  fake::din = {144, 65, 112, 65, 0};
  io.poll(200);
  assert(!graph.held() && notes.back().a == 65 && !notes.back().b);
  assert(io.disable(Din) == Code::Ok);
  assert(io.enable(Din) == Code::Ok);
  fake::din = {65, 100};
  io.poll(201);
  assert(!graph.held());
  puts("MIDI native + APC panel + pedal release + address reuse + ambiguous "
       "twin + DIN fallback OK");
}
static void storage() {
  fake::sd = false;
  assert(io.enable(Card) == Code::IO && !io.plan.used[Card].pins);
  fake::sd = true;
  assert(io.enable(Card) == Code::Ok);
  assert(io.prefetch(io.ids.sd, 7) == Code::Ok);
  Byte buf[32]{};
  assert(graph.access(io.sd, false, 7 * 512 + 1, buf, 32) == Code::Ok &&
         buf[31] == 7);
  assert(graph.access(io.sd, true, 7 * 512, buf, 1) != Code::Ok);
  auto sd = io.sd;
  fake::valid = false;
  assert(io.prefetch(io.ids.sd, 9) == Code::IO);
  assert(graph.access(sd, false, 7 * 512, buf, 32) == Code::Stale);
  auto e = mount(3, 1, 3);
  auto disk = selectPort(14, e, Kind::Storage);
  assert(io.assign(disk) == Code::Ok);
  assert(io.prefetch(14, 3) == Code::Ok);
  Status ok;
  tuh_msc_complete_data_t old{&ok, fake::token};
  assert(io.prefetch(14, 4) == Code::Busy);
  tuh_umount_cb(3);
  mount(3, 1, 3);
  io.poll(250);
  assert(io.prefetch(14, 4) == Code::Ok);
  auto t = d.get(14)->port.ticket;
  diskDone(3, &old);
  assert(graph.access(t, false, 2048, buf, 32) == Code::IO);
  tuh_msc_complete_data_t fresh{&ok, fake::token};
  diskDone(3, &fresh);
  assert(graph.access(t, false, 2048, buf, 32) == Code::Ok && buf[0] == 4);
  assert(graph.access(t, false, 2559, buf, 2) == Code::IO);
  assert(graph.access(t, true, 2048, buf, 1) != Code::Ok);
  tuh_umount_cb(3);
  constexpr auto image = guide();
  io.snapshot(image.data(), 32);
  assert(tud_msc_read10_cb(0, 4, 0, buf, 32) == 32 &&
         !memcmp(buf, "miniMIDI", 8));
  assert(tud_msc_write10_cb(0, 0, 0, buf, 32) < 0 &&
         tud_msc_read10_cb(0, 32, 0, buf, 32) < 0);
  io.snapshot(nullptr, 0);
  puts("Storage missing SD, read, fault retirement, USB stale completion, "
       "bounds, snapshot RO OK");
}
static void mixedHub() {
  mount(1, 3, 2); // APC and storage return on their chosen sockets
  mount(2, 1, 3);
  auto rack = mount(3, 4, 5);
  auto card = mount(4, 2, 0);
  io.poll(260);
  auto in = selectPort(15, rack, Kind::MidiIn);
  auto out = selectPort(16, rack, Kind::MidiOut);
  in.cable = 3;
  out.cable = 2;
  assert(io.assign(in) == Code::Ok && io.assign(out) == Code::Ok);
  assert(io.assign(selectPort(17, card, Kind::AudioOut)) == Code::Ok);
  const auto u = d.hub.usage();
  assert(u.nodes == 4 && u.streams == 6 && u.midi == 2 && u.bytes == 384 &&
         u.reserved == 19 * 256 && u.ns <= inv::periodicNs);
  auto p = graph.patch();
  p.port[p.find(16)].out.channels[0] = bit(6);
  assert(graph.apply(p) == Code::Cycle);
  fake::rx[2] = {{0x39, 144, 72, 90}, {0x38, 128, 72, 0}};
  io.poll(261);
  assert(!graph.held() && notes.back().a == 72);
  p.port[p.find(15)].in = {};
  assert(graph.apply(p) == Code::Ok);
  fake::rx[0] = {{9, 144, 72, 90}, {8, 128, 72, 0}};
  io.poll(262);
  assert(!graph.held() && fake::tx[2].size() == 2 &&
         fake::tx[2][0] == (fake::Packet{0x29, 149, 72, 90}));
  tuh_umount_cb(3);
  assert(!graph.held() && d.get(11) && d.get(14) && d.get(17));
  tuh_umount_cb(4);
  tuh_umount_cb(1);
  tuh_umount_cb(2);
  assert(io.forget(17) == Code::Ok && d.hub.usage().streams == 0);
  auto direct = mount(1, 0, 4);
  assert(d.hub.find(direct)->path == 1 && !d.get(15));
  tuh_umount_cb(1);
  printf("Hub APC + MSC + rack + UAC %u streams %u pipes %u B scratch %u ns "
         "periodic, RX cable 3, loop refused, APC to TX cable 2, direct "
         "fallback OK\n",
         u.streams, u.pipes, u.reserved, u.ns);
}
static unsigned dry;
static void testAudio() {
  // Independent local monitor. Verify all frames across card removal.
  Ticket src{}, sink{};
  IO source{}, monitor{};
  source.pull = [](void *, Frame, unsigned n, int16_t *s) {
    for (unsigned i = 0; i < n; ++i) {
      s[2 * i] = 301;
      s[2 * i + 1] = -111;
    }
    return true;
  };
  monitor.push = [](void *, Frame, unsigned n, const int16_t *s) {
    for (unsigned i = 0; i < n; ++i) {
      assert(s[2 * i] == 301 && s[2 * i + 1] == -111);
      ++dry;
    }
    return true;
  };
  assert(graph.attach({21, Capture, Path::Virtual}, source, src) == Code::Ok);
  assert(graph.attach({22, Playback, Path::Virtual}, monitor, sink) ==
         Code::Ok);
  auto p = graph.patch();
  assert(p.stereo(p.find(21), p.find(22)) && graph.apply(p) == Code::Ok);
  auto a = mount(1, 2, 0);
  assert(io.assign(selectPort(23, a, Kind::AudioIn)) == Code::Unsupported);
  assert(io.assign(selectPort(24, a, Kind::AudioOut)) == Code::Ok);
  assert(graph.patch().routes == 2);
  tud_mount_cb();
  p = graph.patch();
  assert(p.stereo(p.find(21), p.find(24)) &&
         p.stereo(p.find(21), p.find(io.ids.toPC)));
  assert(graph.apply(p) == Code::Ok);
  Byte snapshot[maxBytes];
  auto size = save(graph.patch(), snapshot, sizeof snapshot);
  assert(size && load(snapshot, size, p) == Code::Ok);
  Graph::Audio scratch{};
  assert(graph.render(300, 48, scratch) == Code::Ok && fake::pcBytes == 0 &&
         !iso.mode);
  tusb_control_request_t altPC{};
  altPC.wIndex = 1;
  altPC.wValue = 1;
  assert(tud_audio_set_itf_cb(0, &altPC));
  int16_t input[96]{};
  assert(pull(nullptr, 300, 48, input) && input[95] == 0);
  io.receivePCM = true;
  assert(pull(nullptr, 300, 48, input) && input[95] == 257);
  assert(tud_audio_set_itf_close_ep_cb(0, &altPC) && !io.receivePCM);
  altPC.wIndex = 2;
  altPC.wValue = 1;
  tud_audio_set_itf_cb(0, &altPC);
  assert(!io.sendPCM);
  io.sendPCM = true;
  assert(io.enable(Card) == Code::Busy);
  fake::select = false;
  assert(io.arm(24, 1000) == Code::IO && !iso.mode);
  fake::select = true;
  assert(io.arm(24, 16001) == Code::Invalid);
  assert(io.arm(24, 1000) == Code::Ok && fake::alt == 1);
  for (unsigned i = 1; i < 1000; i++) {
    Frame now = 300 + 48 * i;
    io.poll(now);
    if (i == 500)
      tuh_umount_cb(1);
    unsigned split = i % 47 + 1;
    assert(graph.render(now, split, scratch) == Code::Ok);
    assert(graph.render(now + split, 48 - split, scratch) == Code::Ok);
    if (i < 500) {
      assert(fake::last[0] == 301 && fake::last[1] == -111);
      iso.consumed = iso.produced;
    }
  }
  assert(!iso.mode && dry == 48000 && fake::packets == 499 &&
         fake::pcBytes == 999 * 192);
  auto old = d.hub.usage();
  assert(!old.streams && !old.nodes);
  mount(1, 2, 0);
  io.poll(48400);
  assert(d.get(24) && !iso.mode && graph.patch().routes == 6);
  assert(io.arm(24, 50) == Code::Ok);
  assert(graph.panic(48400) == Code::Ok && !iso.mode && !io.sendPCM);
  io.poll(48401);
  assert(fake::alt == 0);
  assert(graph.resume(48402) == Code::Ok);
  puts("48000 S16 LR monitor frames exact, native 999 packets, host 499 "
       "published, ALT failure, reconnect muted, Panic OK");
}
static void descriptor(const char *path) {
  Byte bytes[1024];
  auto file = fopen(path, "rb");
  assert(file);
  auto n = fread(bytes, 1, sizeof bytes, file);
  fclose(file);
  inv::Node node{};
  assert(inv::discover(node, {bytes, n}, 48000) == inv::Result::Ok);
  unsigned midi = 0, audio = 0, disk = 0;
  for (unsigned i = 0; i < node.count; i++) {
    auto &o = node.options[i];
    midi += o.midi();
    audio += o.audio();
    disk += o.kind == Kind::Storage;
    if (o.audio())
      assert(o.channels == 2 && o.rate == 48000 && o.packet == 192);
  }
  printf("Linked descriptor %zu B MIDI %u audio %u MSC %u\n", n, midi, audio,
         disk);
  assert(midi == 4 && audio == 2 && disk == 1);
  for (unsigned i = 0; i < n; i++)
    assert(!inv::valid({bytes, i}));
}
static void testLink() {
  Graph local;
  Plan plan{Board(R163_BOARD)};
  Peer peer{local, plan};
  if (R163_BOARD != 0) {
    assert(peer.claim() == Code::Unsupported);
    return;
  }
  assert(peer.claim() == Code::Ok && plan.reserve(Host) == Code::Conflict);
  assert(peer.connect(0) == Code::Ok);
  Project p = local.patch();
  assert(p.stereo(1, 0) && local.apply(p) == Code::Cycle);
  p = local.patch();
  assert(p.stereo(1, 2) && local.apply(p) == Code::Ok);
  uint32_t tdm[512]{}, codec[128]{};
  for (unsigned k = 0; k < 64; ++k)
    tdm[k * 8 + 1] = (uint32_t(uint16_t(-int(k) - 1)) << 16) | k;
  peer.service(1, tdm, false, true);
  Graph::Audio scratch;
  assert(local.render(0, 48, scratch) == Code::Ok &&
         local.render(48, 16, scratch) == Code::Ok);
  peer.service(2, codec, true, false);
  for (int k = 0; k < 64; k++) {
    assert(int16_t(codec[k * 2] >> 15) == -k - 1 &&
           int16_t(codec[k * 2 + 1] >> 15) == k);
  }
  peer.service(2, codec, true, false);
  for (auto word : codec)
    assert(!word);
  assert(peer.gaps == 1);
  peer.disconnect(64);
  assert(local.view(Peer::base).state == Code::Absent &&
         plan.reserve(Host) == Code::Ok);
  puts("PiZero HAT interposer model, R146 TDM -> I2S 48+16 frames, cycle, "
       "starvation silence, lease loss OK");
}
int main(int argc, char **argv) {
  assert(argc == 2);
  descriptor(argv[1]);
  testLink();
  checkProfile();
  testMidi();
  storage();
  mixedHub();
  testAudio();
  for (int i = 1; i <= 2; ++i) {
    try {
      io.reboot(i == 1);
      assert(false);
    } catch (int code) {
      assert(code == i && graph.muted());
    }
  }
  puts("ROM and watchdog dispatch OK");
}
