#include "rig.hpp"
#include "guards.hpp"
#include <cassert>
#include <cstdio>
#include <memory>

using namespace r135;
using namespace r135::fixture;
static Rig r;
static auto &m = r.music;
static auto &s = r.sound;
static auto &b = r.browser;
static auto &bus = r.oled.bus;
static unsigned crc = ~0u, steps = 0, events = 0, checks = 0, loud = 0;
static FILE *out;
void waitMs(int ms) {
  while (ms-- > 0) {
    r.render();
    ++steps;
    crc = samples::update(crc, reinterpret_cast<u8 *>(r.block), sizeof r.block);
    for (auto x : r.block)
      loud = std::max(loud, unsigned(std::abs(int(x))));
  }
}
void msg(int c, int status, int a, int v = 0) {
  std::fprintf(out, "[%u,0,%d,%d,%d,%d],\n", m.frames, c, status, a, v);
  bool ok = r.midi(c, status, a, v);
  assert(ok);
  ++events;
}
void down(int n, int v = 98) { msg(0, 144, n, v); }
void up(int n) { msg(0, 128, n); }
void pedal(bool on) { msg(0, 176, 64, on ? 127 : 0); }
void tap(int n) {
  msg(1, 144, n, 127);
  msg(1, 128, n);
}
void turn(int k, int n) { msg(1, 176, 47 + k, n & 127); }
void shift(int n) {
  msg(1, 144, 98, 127);
  tap(n);
  msg(1, 128, 98);
}
void fault(int kind, int v) {
  std::fprintf(out, "[%u,1,%d,%d],\n", m.frames, kind, v);
  r.fault(kind, v);
}
void check(const char *label) {
  u32 lamps[55];
  for (unsigned i = 0; i < 55; ++i)
    lamps[i] = r.lamp(i);
  unsigned image = ~samples::update(~0u, bus.ram.data(), 1024);
  unsigned leds = ~samples::update(~0u, reinterpret_cast<u8 *>(lamps), sizeof lamps);
  std::fprintf(out, "[%u,2,\"%s\",\"%08x\",\"%08x\",\"%08x\",%u,%u,%u,%u,%u,%u],\n", m.frames,
               label, ~crc, image, leds, r.source(), unsigned(b.state), s.count(), b.loc().row,
               r.reader.bytes, m.drops);
  std::printf("%6u ms  %-23s %08x  %7u bytes  %u voices  %s\n", steps, label, ~crc,
              r.reader.bytes, s.count(), b.status());
  assert(!m.drops && !r.clips && !s.mail.overflow);
  ++checks;
}
void factoryShow(model::Wire::Fault fault) {
  auto h = std::make_unique<Rig>();
  h->init();
  h->oled.bus.fault = fault;
  assert(h->player.start(0));
  unsigned state = ~0u;
  for (int i = 0; i < 16000; i++) {
    h->render();
    state = samples::update(state, reinterpret_cast<u8 *>(h->block), sizeof h->block);
  }
  h->render();
  assert(~state == 0x2e57a821 && !h->music.drops && h->player.completed == 1 && !h->clips);
  if (fault != model::Wire::None)
    assert(h->oled.screen.faults >= 7);
  std::printf("R105 factory SHOW OLED %u stereo %08x flash %u, faults %u\n", unsigned(fault),
              ~state, h->music.attacks.hits[1], h->oled.screen.faults);
}
int main(int argc, char **argv) {
  assert(argc == 2);
  test::guardTests();
  factoryShow(model::Wire::None);
  factoryShow(model::Wire::Absent);
  factoryShow(model::Wire::Stuck);
  out = std::fopen(argv[1], "w");
  assert(out);
  std::fprintf(out, "{\"version\":1,\"hz\":48000,\"block\":48,\"events\":[\n");
  r.init();
  assert(r.reader.valid);
  waitMs(220);
  assert(!loud);
  tap(98);
  tap(28);
  waitMs(400);
  assert(b.shown && b.page.total == 6 && b.focus()->id.source == Reed && !r.source());
  r.oled.matches(r.displayed);
  check("Library");
  tap(67);
  waitMs(10);
  tap(67);
  waitMs(90); // right twice
  assert(b.busy() && !r.source());
  down(62);
  waitMs(35);
  pedal(true);
  up(62);
  waitMs(250);
  assert(loud && b.busy());
  check("Builtin while loading");
  turn(8, 1);
  waitMs(600);
  assert(r.source() == Reed && b.state == PhaseUI::Ready && m.song.master == 86);
  bool held = false;
  for (auto &v : m.voice)
    held |= v.key == 62 && v.held && !v.down;
  assert(held);
  down(60);
  waitMs(42);
  up(60);
  waitMs(2);
  assert(s.count() == 1 && s.voices[0].release == 0);
  check("SF2 under sustain");
  tap(66);
  waitMs(12);
  tap(33);
  tap(7);
  waitMs(385);
  assert(r.source() == Reed && b.focus()->id.source == Halo && s.count());
  check("Halo highlighted");
  waitMs(360);
  assert(r.source() == Halo && s.count() == 1);
  down(72);
  waitMs(50);
  assert(r.layers() == 3 && s.count() == 2);
  check("SF2 and DS together");
  // No third PCM window. A busy load may never borrow a ringing one.
  tap(32);
  tap(7);
  waitMs(5);
  tap(7);
  waitMs(5);
  assert(b.state == PhaseUI::Waiting && r.source() == Halo && r.layers() == 3);
  check("Both windows pinned");
  up(72);
  pedal(false);
  waitMs(90);
  assert(b.state == PhaseUI::Loading && !s.count());
  tap(6);
  waitMs(4);
  assert(!b.busy() && r.source() == Halo);
  check("Cancel leaves Halo");
  tap(0);
  waitMs(15);
  fault(4, 1);
  tap(32);
  tap(7);
  waitMs(12);
  assert(b.stale);
  tap(7);
  waitMs(950);
  assert(r.source() == Reed);
  check("Stale reply ignored");
  // Make a quiet, isolated reference of both formats on exactly the same key.
  tap(81);
  waitMs(20);
  turn(8, -1);
  loud = 0;
  down(60);
  waitMs(100);
  assert(loud);
  unsigned reedPeak = loud;
  up(60);
  waitMs(12);
  assert(!s.count());
  check("Reed C4");
  tap(0);
  waitMs(10);
  tap(33);
  fault(1, 1);
  tap(7);
  waitMs(440);
  assert(b.error == State::Missing && r.source() == Reed);
  check("Missing WAV");
  down(65);
  waitMs(12);
  up(65);
  tap(7);
  waitMs(770);
  assert(r.source() == Halo);
  tap(81);
  waitMs(20);
  loud = 0;
  down(60);
  waitMs(100);
  assert(loud && loud != reedPeak);
  unsigned haloPeak = loud;
  up(60);
  waitMs(90);
  assert(!s.count());
  check("Retry Halo C4");
  tap(37);
  tap(7);
  waitMs(360);
  assert(b.error == State::Unsupported && r.source() == Halo);
  check("Unsupported format");
  tap(34);
  fault(3, 1);
  tap(7);
  waitMs(60);
  assert(b.error == State::BadData && r.source() == Halo);
  check("Bad checksum");
  tap(7);
  waitMs(2000);
  assert(r.source() == Pocket);
  auto &kit = s.slots[s.current - 1].program;
  assert(kit.shortened && kit.count == 8);
  unsigned un = s.unassigned;
  down(37);
  waitMs(1);
  up(37);
  assert(s.unassigned == un + 1 && !s.count());
  for (auto n : {36, 38, 42, 46, 39, 41, 45, 49}) {
    down(n);
    waitMs(10);
    assert(s.count() && s.voices[0].key == n);
    up(n);
    waitMs(95);
  }
  check("Pocket eight zones");
  tap(35);
  tap(7);
  waitMs(3);
  assert(b.page.count == 4 && b.page.total == 384 && b.reading);
  assert(!std::strcmp(b.page.items[0].name, b.page.items[1].name) &&
         !(b.page.items[0].id == b.page.items[1].id));
  check("First four of 384");
  tap(65);
  waitMs(48);
  assert(b.loc().row == 1);
  turn(2, 2);
  waitMs(45);
  turn(3, 1);
  waitMs(45);
  assert(b.loc().row == 193);
  turn(1, -2);
  waitMs(40);
  assert(b.loc().row == 191);
  tap(4);
  waitMs(40);
  tap(2);
  waitMs(40);
  assert(b.loc().row == 351 && b.focus()->id.bank == 2 && b.focus()->id.program == 95);
  tap(1);
  waitMs(40);
  tap(3);
  waitMs(320);
  assert(b.loc().row == 191);
  check("Scroll bank and page");
  msg(0, 176, 0, 0);
  msg(0, 176, 32, 1);
  msg(0, 192, 103);
  waitMs(1450);
  assert(r.source() == Atlas && b.current()->id.program == 103 && b.current()->id.bank == 1);
  check("Bank 1 program 103");
  msg(0, 176, 32, 12);
  msg(0, 192, 0);
  waitMs(80);
  assert(b.error == State::NoProgram && b.current()->id.program == 103);
  tap(7);
  waitMs(50);
  msg(0, 176, 32, 2);
  msg(0, 192, 127);
  waitMs(1350);
  assert(b.loc().row == 383 && b.current()->id.bank == 2 && b.current()->id.program == 127);
  check("Last preset 383");
  tap(0);
  waitMs(15);
  tap(36);
  for (int i = 0; i < 4; i++) {
    tap(7);
    waitMs(10);
  }
  assert(b.depth == 4 && b.focus()->id.source == East);
  waitMs(480);
  check("Long name start");
  auto start = bus.ram;
  waitMs(3300);
  assert(bus.ram != start && std::strstr(r.displayed.line[1], "EAST"));
  check("Long name scrolled");
  tap(7);
  waitMs(10);
  auto east = *b.focus();
  tap(0);
  waitMs(10);
  tap(65);
  tap(7);
  waitMs(20);
  assert(b.depth == 5 && !std::strcmp(east.name, b.focus()->name) &&
         east.id.source != b.focus()->id.source);
  tap(7);
  waitMs(15);
  tap(7);
  waitMs(980);
  assert(r.source() == AliasWest);
  assert(std::strstr(b.sourceLabel[s.current - 1], "Reed.sf2") &&
         std::strstr(b.sourceLabel[s.current - 1], "West"));
  check("Same name different path");
  for (int i = 0; i < 6; i++) {
    tap(0);
    waitMs(12);
  }
  assert(!b.depth && b.loc().row == 4);
  tap(33);
  fault(2, 1);
  tap(7);
  tap(91);
  waitMs(500);
  down(69);
  waitMs(140);
  up(69);
  waitMs(920);
  assert(b.error == State::TimedOut && b.timeouts == 1 && r.source() == AliasWest &&
         m.seq.transport().playing);
  check("Timeout with band");
  fault(2, 0);
  fault(0, 110000);
  fault(5, 1);
  tap(7);
  waitMs(1000);
  assert(r.oled.screen.faults && b.busy());
  down(60);
  down(64);
  down(67);
  pedal(true);
  waitMs(55);
  up(60);
  up(64);
  up(67);
  waitMs(100);
  assert(s.count() == 3 && m.seq.transport().playing);
  check("No OLED slow storage");
  pedal(false);
  waitMs(30);
  assert(!s.count());
  waitMs(1180);
  assert(r.source() == Halo && b.state == PhaseUI::Ready);
  down(62);
  waitMs(50);
  pedal(true);
  up(62);
  waitMs(5);
  tap(32);
  tap(7);
  waitMs(20);
  tap(7);
  waitMs(170);
  assert(b.busy() && r.source() == Halo);
  shift(81);
  loud = 0;
  waitMs(1);
  assert(!loud && !s.count() && !b.busy() && !m.seq.transport().playing && m.panic);
  tap(93);
  down(60);
  waitMs(60);
  up(60);
  assert(!loud && m.panic);
  check("Panic one block");
  fault(5, 0);
  fault(0, 34000);
  waitMs(2320);
  r.oled.matches(r.displayed);
  assert(r.displayed.mode == r113::Mode::Panic);
  assert(!loud);
  check("Panic repaint");
  tap(91);
  waitMs(40);
  assert(!m.panic && loud);
  tap(81);
  waitMs(10);
  tap(5);
  waitMs(340);
  assert(!r.source() && !s.count());
  check("Built-in restored");
  tap(98);
  tap(35);
  tap(91);
  waitMs(70);
  assert(r.panel.page == live::Scenes && m.seq.transport().playing);
  tap(98);
  tap(28);
  waitMs(25);
  assert(b.shown && m.seq.transport().playing);
  tap(81);
  waitMs(15);
  tap(0);
  waitMs(10);
  tap(33);
  tap(7);
  waitMs(780);
  assert(r.source() == Halo);
  down(64);
  pedal(true);
  waitMs(10);
  assert(s.count());
  fault(7, 0);
  waitMs(5);
  assert(!s.count());
  check("Detach releases");
  tap(5);
  waitMs(8);
  tap(81);
  loud = 0;
  waitMs(320);
  assert(!loud);
  check("Silent finish");
  std::fprintf(out, "[%u,3]],\"crc32\":\"%08x\"}\n", m.frames, ~crc);
  std::fclose(out);
  std::printf("%u packets, %u checks, %u frames. C4 peaks %u %u, %u load reads, %u stale "
              "notices, %u OLED frames, %u OLED faults, %u clips, %u drops, final silence\n",
              events, checks, m.frames, reedPeak, haloPeak, r.reader.reads, b.stale,
              r.oled.screen.frames, r.oled.screen.faults, r.clips, m.drops);
}
