#include "rp.cpp"
#include "console.hpp"
#include <fstream>
using namespace pizero;
struct Fixture {
  const char *name;
  uint16_t vid, pid;
  unsigned hz;
  const char *source;
  bridge::Bytes config;
};
#include "captures.inc"
namespace r163 {
// Handshake and DMA interrupts have no physical counterpart here.
Code startLink(Peer &p, bool) {
  auto rc = p.claim();
  return rc == Code::Ok ? p.connect(0) : rc;
}
void stopLink(Peer &p, Frame f) {
  if (p.plan.used[LinkBus].pins)
    p.disconnect(f);
}
} // namespace r163
struct Mock {
  bool available{}, lost{}, backlight{};
  unsigned tiles{}, opens{};
  Byte mask{};
  bool supports(hat::Mode m, uint32_t reserved) { return m == hat::Mode::RpExpander && !reserved; }
  bool open(hat::Mode) {
    ++opens;
    return available;
  }
  void close() { backlight = false; }
  bool read(Byte &m) {
    m = mask;
    return !lost;
  }
  bool light(bool v) { return backlight = v; }
  bool reset(bool) { return true; }
  bool command(Byte id, const Byte *p, unsigned n) {
    if (id == 0x2c) {
      assert(n == 1920 && p);
      ++tiles;
    }
    return true;
  }
};
static mm164::Player player({nullptr, nullptr, nullptr, Media::store()});
static Rig r(player);
static Media media;
static hat::Panel<Mock> lcd;
static Console<Mock> app{r, media, lcd};
void cmd(const char *s, const char *want = "ok") {
  auto ans = app.run(s);
  if (strcmp(ans, want)) {
    fprintf(stderr, "%s => %s, expected %s\n", s, ans, want);
    abort();
  }
}
void tick(unsigned count = 1) {
  while (count--) {
    r.io.poll(player.frame());
    if (lcd.state == hat::Result::Ready)
      lcd.tick(r.keys, player.frame(), player.frame() / 48, r.screen());
    app.tick();
  }
}
void button(Byte key) {
  lcd.bus.mask = key;
  tick(15);
}
void tap(Byte key) {
  button(key);
  button(0);
}
bool audible() {
  for (auto s : r.block)
    if (s)
      return true;
  return false;
}
void mount(unsigned a, unsigned i) {
  auto &f = fixtures[i];
  fake::hubPort[a] = 3;
  fake::vid[a] = f.vid;
  fake::pid[a] = f.pid;
  alignas(4) Byte raw[1024]{};
  memcpy(raw, f.config.data(), f.config.size());
  assert(r163::tuh_enum_descriptor_configuration_cb(
      a, 0, reinterpret_cast<tusb_desc_configuration_t *>(raw)));
  r163::tuh_mount_cb(a);
}
void bind(unsigned addr, unsigned key, unsigned opt) {
  char buf[64];
  snprintf(buf, sizeof buf, "bind %u %u %u", key, unsigned(r163::epoch[addr]), opt);
  cmd(buf, "ready");
}
void buses() {
  static mm164::Player other;
  static Rig bus(other);
  static hat::Panel<Mock> no;
  Console<Mock> c{bus, media, no};
  assert(bus.start());
  for (auto s : {"link base", "link follower"}) {
    assert(!strcmp(c.run(s), "ready"));
    assert(!bus.startHat(no) && !no.bus.opens);
    assert(bus.io.enable(r163::Host) == Code::Conflict);
    assert(bus.io.enable(r163::Card) == Code::Busy);
    assert(bus.enable() && other.play(1, 144, 60, 101));
    assert(bus.render(48) && bus.render(48));
    uint32_t tdm[512]{}, codec[128]{};
    bus.peer.service(0, tdm, false, false);
    bus.peer.service(2, codec, true, false);
    bool hit = false;
    for (int i = 0; i < 64; i++) {
      assert((tdm[i * 8 + 1] >> 16) == ((codec[2 * i] >> 15) & 65535));
      if (tdm[i * 8 + 1])
        hit = true;
    }
    assert(hit && !bus.peer.gaps);
    assert(!strcmp(c.run("link off"), "ok"));
  }
  r163::owner = nullptr;
  puts("Base and follower simulated admission, TDM pair and codec PCM agree. HAT, host and live SD "
       "refused.");
}
int main(int argc, char **argv) {
  assert(argc == 2 || argc == 3);
  std::ifstream f(argv[1], std::ios::binary);
  disk.assign(std::istreambuf_iterator<char>(f), {});
  assert(disk.size() == 131072);
  memset(scratch, 255, total);
  media.factory = Media::Source::bytes(disk.data() + 2560, mm161::le(disk.data() + 2564));
  buses();
  assert(media.boot(player, app.fault) && !app.fault && r.start());
  if (argc == 3) {
    r163::tud_mount_cb();
    tusb_control_request_t alt{};
    alt.wIndex = 2;
    alt.wValue = 1;
    r163::tud_audio_set_itf_cb(0, &alt);
    tick(500);
    cmd("prepare tape");
    cmd("on");
    cmd("pc");
    cmd("concert");
    unsigned count = 0;
    while (app.concert.running && count < 6400) {
      tick();
      if (!(count % 4))
        r.paint((count / 4) & 1);
      ++count;
    }
    if (app.fault || player.error)
      fprintf(stderr, "concert pos %u: %s\n", app.concert.index, app.run("id"));
    assert(!app.fault && !player.error && !app.concert.running && player.tape.take() == 2);
    std::ifstream gold(argv[2], std::ios::binary);
    std::vector<Byte> expected(std::istreambuf_iterator<char>(gold), {});
    assert(expected.size() == 1600000 && monitor.size() >= 304000 * 4);
    for (unsigned i = 0; i < 304000 * 4; i++)
      if (expected[i] != monitor[i]) {
        fprintf(stderr, "concert difference at frame %u got %u vs %u\n", i / 4, monitor[i],
                expected[i]);
        abort();
      }
    cmd("off", "quiet");
    tick();
    cmd("save 1");
    auto copy = media.source(1);
    std::ifstream original("reference/After.mmp", std::ios::binary);
    std::vector<Byte> file(std::istreambuf_iterator<char>(original), {});
    assert(file.size() == copy.size && !memcmp(copy.memory, file.data(), copy.size));
    puts("Firmware concert command after 500 quiet ticks, native PCM exact through frame 303999, "
         "both takes saved.");
    return 0;
  }
  tick();
  assert(!audible() && !player.enabled && !lcd.bus.opens);
  cmd("hat isolated", "expander unavailable");
  cmd("link base", "conflict");
  assert(!r.io.plan.used[r163::LinkBus].pins);
  cmd("sd", "ready");
  cmd("import 1");
  assert(!memcmp(media.source(1).memory, media.factory.memory, media.factory.size));
  cmd("boot 1");
  scratch[Media::offset(1) + 2000] ^= 1;
  static mm164::Player fallback;
  const char *fault = nullptr;
  Media reboot{media.factory};
  assert(reboot.boot(fallback, fault) && fault && !reboot.active && !fallback.enabled);
  scratch[Media::offset(1) + 2000] ^= 1;
  cmd("save 1", "refused");
  cmd("boot 0");
  scratch[prefs + media.journal * sector] ^= 1;
  media.recover();
  assert(media.selected == 1);
  cmd("boot 0");
  disk[3200] ^= 1;
  cmd("import 2", "refused");
  disk[3200] ^= 1;
  assert(!Media::put(total - 1, disk.data(), 3));
  fake::valid = false;
  assert(r.io.prefetch(SD, 1) == Code::IO && !r.io.sd.generation);
  fake::valid = true;
  cmd("sd", "ready");
  puts("Headless, absent expander, FAT12 through SD, import, checksum refusal, card loss and boot "
       "rollback passed.");
  r163::tud_mount_cb();
  cmd("pc", "refused");
  cmd("on");
  tusb_control_request_t alt{};
  alt.wIndex = 2;
  alt.wValue = 1;
  r163::tud_audio_set_itf_cb(0, &alt);
  cmd("pc");
  assert(r.io.prefetch(SD, 0) == Code::Busy);
  fake::rx[4] = {{9, 144, 62, 100}, {11, 176, 64, 127}};
  tick(20);
  assert(audible() && player.graph.held() && monitor.size() == 20 * 192);
  auto old = r.tickets[0];
  r163::tud_umount_cb();
  assert(!player.graph.held() && !r.io.sendPCM);
  r163::tud_mount_cb();
  assert(player.receive(old, 144, 61, 72) == Code::Stale);
  cmd("map 1 3", "ready");
  assert(r.screen().routes[0] == 3);
  cmd("map 1 1", "ready");
  cmd("native 102");
  assert(strlen(app.run("lights 0")) == 146);
  for (int i = 0; i < 8; i++)
    r.paint(0);
  assert(fake::tx[4].size() == 55);
  cmd("native 104");
  assert(player.piano.attached());
  cmd("native 101");
  assert(!player.piano.attached());
  cmd("panic", "quiet");
  tick(5);
  assert(!audible());
  cmd("on");
  cmd("host", "ready");
  mount(1, 2);
  bind(1, 105, 0);
  bind(1, 106, 2);
  for (int i = 0; i < 8; i++)
    r.paint(1);
  assert(fake::tx[0].size() == 55);
  fake::rx[0] = {{9, 144, 63, 100}, {25, 144, 98, 127}, {24, 128, 98, 0}};
  tick(10);
  assert(audible() && player.b.connected());
  r163::tuh_umount_cb(1);
  tick();
  assert(!player.b.connected());
  mount(2, 2);
  tick(2);
  assert(player.b.connected());
  r163::tuh_umount_cb(2);
  tick();
  mount(3, 0);
  auto node = r.io.devices.hub.find(r163::epoch[3]);
  assert(node);
  for (Byte i = 0; i < node->count; i++)
    if (node->options[i].kind == r163::Kind::AudioOut) {
      bind(3, Speaker, i);
      break;
    }
  cmd("arm 16001", "invalid");
  cmd("arm 50", "ready");
  tick(4);
  assert(iso.mode);
  cmd("panic", "quiet");
  tick();
  r163::tuh_umount_cb(3);
  puts("Native MIDI/PCM, pedal loss, stale ticket, P85, APC host reconnect, 2 x 55 lamps, bounded "
       "host audio and Panic passed.");
  lcd.bus.available = true;
  cmd("hat isolated");
  tick(600);
  assert(lcd.bus.tiles >= 60 && lcd.bus.backlight);
  tap(hat::K1);
  assert(player.enabled);
  button(hat::Center);
  assert(audible());
  button(0);
  tap(hat::Down);
  tap(hat::Down);
  tap(hat::K2);
  cmd("seek 5");
  tick();
  auto view = r.keys.screen(r.screen());
  assert(view.first == 4 && view.state.step == 4 && view.state.running);
  int rows = player.song.rows();
  button(hat::Center);
  assert(player.song.rows() != rows);
  cmd("seek 9");
  button(0);
  assert(r.keys.screen(r.screen()).first == 8 && player.song.rows() != rows);
  tap(hat::K3);
  assert(!player.enabled && !audible());
  lcd.bus.lost = true;
  tick();
  assert(lcd.state == hat::Result::Failed && !lcd.bus.backlight);
  cmd("link follower", "conflict");
  cmd("on");
  cmd("note 1 60 101");
  tick(12);
  assert(audible());
  cmd("off", "quiet");
  tick();
  cmd("stop");
  cmd("prepare tape");
  cmd("on");
  cmd("print");
  cmd("note 1 60 100");
  tick(50);
  cmd("note 1 60 0");
  tick(950);
  assert(player.tape.take() == 1);
  cmd("dub");
  tick(1000);
  assert(player.tape.take() == 2);
  cmd("stop");
  cmd("off", "quiet");
  tick();
  cmd("save 2");
  cmd("boot 2");
  static mm164::Player reopened;
  Media saved{media.factory};
  fault = nullptr;
  assert(saved.boot(reopened, fault) && !fault && saved.active == 2 && !reopened.enabled &&
         reopened.tape.take() == 2);
  assert(!saved.writable(2));
  cmd("undo");
  puts("LCD tiles, local note, follow 5/9, edit across jump, Panic, panel loss, headless recovery, "
       "print, dub, save, reopen and undo passed.");
  for (int n : {1, 2}) {
    try {
      app.run(n == 1 ? "bootsel" : "reboot");
      assert(false);
    } catch (int result) {
      assert(result == n);
    }
  }
  puts("Both simulated recovery calls reached. No hardware.");
}
