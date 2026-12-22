#include "console.hpp"
#include "export.hpp"
#include "sim.hpp"
#include <fstream>
#include <string>
using namespace crossing;
static Takes store;
static Engine p({nullptr, nullptr, nullptr, store.store()});
static Rig r(p);
static Console control(r);
static std::vector<uint8_t> stream;
static bool sendData(const void *ptr, unsigned n) {
  auto v = static_cast<const Byte *>(ptr);
  stream.insert(stream.end(), v, v + n);
  return true;
}
static void check(const char *s, const char *expected = "ready") {
  auto reply = control.command(s);
  if (strcmp(reply, expected)) {
    fprintf(stderr, "%s: %s vs %s\n", s, reply, expected);
    abort();
  }
}
static void tick(unsigned n) {
  while (n--) {
    r.poll();
    assert(r.render(48));
  }
}
static std::vector<Byte> load(const char *path) {
  std::ifstream in(path, std::ios::binary);
  assert(in);
  return {std::istreambuf_iterator<char>(in), {}};
}
int main(int argc, char **argv) {
  assert(argc == 4 || argc == 2);
  auto data = load(argv[1]);
  assert(p.open(mm161::Source::bytes(data.data(), data.size())));
  assert(r.start());
  if (argc == 2) {
    assert(p.project.version() == 3 && p.tape.take() == 2 &&
           p.tape.previous() == 1 && p.tape.frames() == pages * 480);
    assert(!p.enabled && !p.song.transport().playing && !p.tape.active());
    check("enable", "local only");
    check("loop", "ok");
    tick(10 * pages);
    assert(r.peak);
    check("stop");
    check("undo", "ok");
    assert(p.tape.take() == 1);
    puts("Short export reopened stopped, playback and undo passed");
    return 0;
  }
  constexpr auto b = Board(profile);
  auto info = board[b];
  assert(capacity(b).admit(1, 1) == Code::Memory);
  assert(capacity(b, 8 << 20).admit(1, 8 << 20) ==
         (b == WeAct ? Code::Ok : Code::Memory));
  assert(capacity(b).admit(300000, 0) ==
         (b == WeAct ? Code::Ok : Code::Memory));
  assert(!fits(b, {b, 0x10000000, 330000, false}) &&
         !fits(b, {PiZero, 0x10000000, 330000, true}));
  assert(!fits(b, {b, 0x10010000, 5000, true}) &&
         !fits(b, {b, 0x10000000, 17000000, true}));
  auto descriptor = load(argv[2]);
  inv::Node node{};
  assert(inv::discover(node, {descriptor.data(), descriptor.size()}, 48000) ==
         inv::Result::Ok);
  unsigned midi = 0, audio = 0, disk = 0;
  for (unsigned i = 0; i < node.count; i++) {
    auto &o = node.options[i];
    midi += o.midi();
    audio += o.audio();
    disk += o.kind == Kind::Storage;
  }
  assert(midi == 4 && audio == 2 && disk == 1);
  printf("%s %uMHz D+%u UART%u SD%u linked USB descriptor MIDI 4 audio 2 MSC "
         "1, missing PSRAM refused, 8 MiB model %s\n",
         info.name, info.mhz, info.dp, info.tx, info.sck,
         profile == 1 ? "admitted" : "refused");
  tick(1);
  assert(!r.peak);
  fake::sd = false;
  assert(r.io.enable(Card) == Code::IO);
  fake::sd = true;
  check("sd");
  check("read 207 5");
  Byte buf[4];
  assert(r.wire.access(r.io.sd, false, 2560, buf, 4) == Code::Ok &&
         buf[0] == 5);
  assert(r.wire.access(r.io.sd, true, 2560, buf, 4) != Code::Ok);
  fake::valid = false;
  assert(r.io.prefetch(207, 4) == Code::IO);
  fake::free = false;
  assert(r.io.enable(Host) == Code::Conflict);
  fake::free = true;
  check("host");
  assert(fake::dp == info.dp && fake::dma == 7);
  assert(r.io.plan.reserve(Aux, {pins(info.dp)}) == Code::Conflict);
  check("din");
  fake::din = {144, 63, 100};
  tick(1);
  assert(p.graph.held() == 1);
  check("din off");
  assert(!p.graph.held());
  tud_mount_cb();
  sim::pcOpen();
  check("keys");
  assert(!r.io.sendPCM);
  auto rack = sim::mount(1, 4, 4);
  assert(r.bind(midiOut, rack, 1) == Code::Ok);
  check("out 1 32");
  auto adapter = sim::mount(2, 2, 0);
  auto n = r.io.devices.hub.find(adapter);
  for (Byte i = 0; i < n->count; i++)
    if (n->options[i].kind == Kind::AudioOut)
      assert(r.bind(usbOut, adapter, i) == Code::Ok);
  check("arm 20", "enable first");
  check("enable");
  check("arm 20");
  fake::rx[4] = {{9, 144, 61, 103}};
  tick(4);
  assert(p.graph.held() == 1 && fake::tx[0].size() &&
         fake::tx[0][0][1] == 149 && r.peak);
  assert(fake::packets == 4 && fake::pcBytes == 768);
  assert(!memcmp(fake::last, r.block, 192));
  tuh_umount_cb(2);
  tick(2);
  assert(!iso.mode && fake::pcBytes == 1152 && p.graph.held() == 1);
  sim::mount(2, 2, 0);
  tick(1);
  assert(!iso.mode);
  tud_umount_cb();
  assert(!p.graph.held() && !r.io.sendPCM);
  assert(fake::tx[0].back()[0] == 8);
  tuh_umount_cb(1);
  tuh_umount_cb(2);
  auto pair = sim::mount(1, 1, 2);
  assert(r.bind(102, pair, 0) == Code::Ok && r.bind(103, pair, 2) == Code::Ok);
  assert(strlen(control.command("lights 0")) == 146);
  check("forget 102");
  check("where 103", "absent");
  assert(!p.a.connected() && !r.roles[1].generation && !r.roles[2].generation);
  tuh_umount_cb(1);
  check("panic");
  tick(10);
  check("resume");
  check("print 100", "take exceeds RAM");
  char text[48];
  snprintf(text, sizeof text, "print %u", pages);
  check(text, "ok");
  check("note 1 60 105");
  tick(10 * pages - 1);
  check("note 1 60 0");
  tick(1);
  assert(p.tape.take() == 1);
  check("dub", "ok");
  check("note 1 65 96");
  tick(10 * pages - 1);
  check("note 1 65 0");
  tick(1);
  assert(p.tape.take() == 2 && p.tape.previous() == 1);
  check("stop");
  check("panic");
  check("mute");
  check("resume");
  sendData("MM166\n", 6);
  Export transfer{sendData};
  assert(transfer.save(p));
  std::ofstream out(argv[3], std::ios::binary);
  out.write(reinterpret_cast<char *>(stream.data()), stream.size());
  out.close();
  printf("native keys -> ch6, host loss leaves native PCM, SD fault, DIN "
         "fallback, RAM take + overdub %u frames each, oversized refused, %zu "
         "framed export bytes\n",
         pages * 480, stream.size());
  for (int i = 1; i <= 2; ++i) {
    try {
      control.command(i == 1 ? "bootsel" : "reboot");
      assert(false);
    } catch (int code) {
      assert(code == i && p.graph.muted() && !p.enabled && !r.io.sendPCM &&
             !iso.mode);
    }
  }
  puts("silent BOOTSEL and watchdog dispatch passed");
}
