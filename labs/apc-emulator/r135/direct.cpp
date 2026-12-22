#include "raw_fixture.hpp"
#include "browser.hpp"
#include "../r105/answer.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <map>
#include <vector>
#include <string>

using namespace r135;
using namespace r135::fixture;
static r101::Digital io;
static r97::Speaker<r101::Digital> sink(io);
static r101::Player<r101::Digital> player(sink);
static auto &p = player.p;
static auto &s = p.m.library;
static Reader134<Catalog> raw;
static Browser<Reader134<Catalog>> browser(s, raw);
static unsigned now;
static int16_t pcm[96];

void run(unsigned count) {
  while (count--) {
    player.render(pcm);
    for (int i = 0; i < 10; i++) {
      browser.poll(now);
      now += 100;
    }
  }
}
void tap(int n) {
  p.event(1, 144, n, 127);
  p.event(1, 128, n, 0);
}
void play(int key) {
  auto strikes = s.strikes;
  p.event(0, 144, key, 99);
  run(10);
  assert(s.count() && s.strikes > strikes);
  p.event(0, 128, key, 0);
  run(90);
  assert(!s.count());
}
void ready(unsigned id) {
  run(1200);
  auto it = browser.current();
  std::printf("R134 %s source %u, %u reads, %u bytes\n", browser.status(),
              it ? it->id.source : 0, raw.catalog.metadata, raw.catalog.bytes);
  assert(it && it->id.source == id && browser.state == PhaseUI::Ready);
}
// Use the same adapter against the separate generated loose R134 folder.
struct Loose : Catalog {
  std::map<std::string, std::vector<uint8_t>> files;
  const char *selected = nullptr;
  unsigned xmlRevision = 0;
  const char *resolve(u32) const { return selected; }
  void open(const char *p) {
    std::ifstream in(std::string("build/r135/R134-Lab/") + p, std::ios::binary);
    assert(in.good());
    files[p] = {std::istreambuf_iterator<char>(in), {}};
  }
  r134::IO io() {
    return {this,
            [](void *c, const char *p, r134::Stamp &s) {
              auto &a = *static_cast<Loose *>(c);
              if (!a.files.count(p))
                return false;
              s = {u32(a.files.at(p).size()),
                   a.revision + (r134::suffix(p, ".dspreset") ? a.xmlRevision : 0)};
              return true;
            },
            [](void *c, const char *p, u32 at, u8 *dst, unsigned n) {
              auto &a = *static_cast<Loose *>(c);
              if (!a.files.count(p))
                return false;
              auto &file = a.files.at(p);
              if (at > file.size() || n > file.size() - at || n > 2048)
                return false;
              std::memcpy(dst, file.data() + at, n);
              a.bytes += n;
              return true;
            },
            nullptr};
  }
  unsigned spacingUs() const { return 1000; }
};
static Reader134<Loose> loose;
static Program patch;
static Page listing;
State load(const char *filename) {
  loose.catalog.selected = filename;
  loose.begin({42, Op::Load, {0, 0}, {42, 0, 0, 0, Kind::DS}}, listing, &patch, 0);
  for (unsigned i = 0; i < 200; ++i) {
    auto n = loose.poll(i * 1000);
    if (n.state == State::Pending || n.state == State::More)
      continue;
    if (n.state == State::Done)
      std::printf("Loose %s ready, %u zones, trim %d\n", filename, patch.count,
                  patch.shortened);
    else
      std::printf("Loose %s %s\n", filename, reason(n.state));
    return n.state;
  }
  return State::TimedOut;
}
int main() {
  player.init();
  raw.init();
  tap(98);
  tap(28);
  run(20);
  tap(7);
  run(15);
  tap(7);
  ready(Reed);
  play(60);
  tap(0);
  run(12);
  tap(33);
  tap(7);
  ready(Halo);
  play(72);
  tap(37);
  tap(7);
  run(30);
  assert(browser.error == State::Unsupported && browser.current()->id.source == Halo);
  play(72);
  tap(34);
  tap(7);
  ready(Pocket);
  play(36);
  tap(35);
  tap(7);
  run(100);
  assert(browser.page.total == 384 && browser.page.count == 32);
  p.event(0, 176, 32, 1);
  p.event(0, 192, 103, 0);
  ready(Atlas);
  assert(browser.current()->id.bank == 1 && browser.current()->id.program == 103);
  play(60);
  tap(4);
  run(25);
  assert(browser.loc().row == 359);
  tap(7);
  run(7);
  ++raw.catalog.revision;
  run(280);
  assert(browser.state == PhaseUI::Error && browser.error == State::Changed &&
         browser.current()->id.bank == 1);
  tap(7);
  run(9);
  tap(6);
  run(100);
  assert(browser.state == PhaseUI::Cancelled && browser.current()->id.bank == 1);
  tap(7);
  ready(Atlas);
  assert(browser.current()->id.bank == 2);
  p.event(0, 144, 63, 92);
  run(10);
  assert(s.count());
  tap(98);
  tap(35);
  run(15);
  assert(p.page == live::Scenes && !browser.shown && s.count());
  p.event(0, 128, 63, 0);
  run(95);
  assert(!s.count());
  tap(98);
  tap(28);
  run(20);
  assert(browser.loc().row == 359 && browser.current()->id.bank == 2);
  raw.catalog.mounted = false;
  tap(7);
  run(8);
  assert(browser.error == State::Missing && browser.current()->id.bank == 2);
  play(62);
  raw.catalog.mounted = true;
  tap(7);
  ready(Atlas);
  assert(!p.m.drops);
  for (auto *name : {"Wood.dspreset", "Switch.dspreset", "Dusk.dspreset", "Lantern.dspreset",
                     "Waves/Wood.wav", "Waves/Felt.wav", "Waves/Wire.wav", "Waves/Dusk.wav",
                     "Waves/North.wav", "Waves/South.wav"})
    loose.catalog.open(name);
  assert(load("Wood.dspreset") == State::Done && patch.count == 1);
  loose.begin({43, Op::Load, {0, 0}, {42, 0, 0, 0, Kind::DS}}, listing, &patch, 0);
  assert(loose.poll(0).state == State::More);
  ++loose.catalog.xmlRevision;
  State changed = State::More;
  for (unsigned i = 1; i < 200 && changed == State::More; ++i)
    changed = loose.poll(i * 1000).state;
  assert(changed == State::Changed);
  assert(load("Switch.dspreset") == State::Done && patch.count == 3);
  static Sound isolated;
  isolated.slots[0].program = patch;
  isolated.choose(1);
  for (int key : {59, 60})
    for (int vel : {79, 80}) {
      isolated.silence();
      assert(isolated.attack(0, key, vel));
      assert(isolated.count() == 1 + unsigned(key == 60 && vel == 80));
      int peak = 0;
      for (int i = 0; i < 200; ++i)
        peak = std::max(peak, std::abs(isolated.mix()));
      assert(peak);
    }
  assert(load("Dusk.dspreset") == State::Done && patch.shortened);
  assert(load("Lantern.dspreset") == State::Unsupported);
  loose.catalog.files.erase("Waves/Wood.wav");
  assert(load("Wood.dspreset") == State::Missing);
  std::puts("Direct page, selection, stamp change, cancellation, WAV loss, velocity layers and "
            "loop refusal OK");
}
