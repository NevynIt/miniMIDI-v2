// Exercise the parser, one-credit adapter and music owner independently.
#include "fixture.hpp"
#include "mailbox.hpp"
#include "vectors.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <new>
#include <string>
using namespace demo;
static Band band;
static Reply reply;
static auto &m = band.music;
static auto &c = band.console;
static void reset() {
  band.~Band();
  new (&band) Band;
}
static void run(int n) {
  while (n-- > 0)
    band.tick();
  assert(m.frames == 48 * band.block && !m.drops);
}
static Code request(const Command &cmd) {
  return c.handle(cmd, reply, &band.costs);
}
static Command tone(u32 id = 2, u32 base = 1) {
  Command v{'T', 2, 15};
  put(v.data, 701);
  put(v.data + 4, id);
  put(v.data + 8, base);
  v.data[12] = 2;
  v.data[13] = 0;
  v.data[14] = 100;
  return v;
}
static void intact() {
  assert(c.revision() == 1 && m.song.clip[2][0].steps[24].key == 72);
}
static void lines() {
  constexpr char hello[] = "M1H0100A14B\n";
  auto line = std::string(hello);
  for (unsigned i = 0; i < line.size(); ++i) {
    band.line.clear();
    assert(!*band.input(line.substr(0, i).c_str()));
    run(1);
    assert(!std::strncmp(band.input(line.substr(i).c_str()), "M1H010000", 9));
  }
  for (unsigned i = 2; i < line.size() - 1; ++i) {
    auto broken = line;
    broken[i] ^= 1;
    assert(!std::strcmp(band.input(broken.c_str()), "invalid\n"));
  }
  assert(!std::strcmp(band.input("M1P0123PANIC\n"), "invalid\n"));
  auto tooLong = std::string(72, 'A') + "BOOTSEL\n";
  assert(!std::strcmp(band.input(tooLong.c_str()), "invalid\n"));
  assert(!std::strcmp(band.input("M1H\001\n"), "invalid\n"));
  for (auto cmd : {"INFO", "STATS", "PANIC", "BOOTSEL", "REBOOT", "ROLES 00"}) {
    auto native = std::string(cmd) + "\r\n";
    unsigned seen = 0;
    for (char ch : native) {
      auto e = band.line.feed(ch, band.cmd);
      if (e == Line::more) continue;
      assert(e == Line::legacy && !std::strcmp(band.line.text, cmd));
      ++seen;
    }
    assert(seen == 1);
    native = std::string(cmd) + "\n";
    assert(!std::strcmp(band.input(native.c_str()), "native\n"));
    assert(!std::strcmp(band.line.text, cmd));
  }
  assert(!*band.input("M1H01"));
  band.connect(false);
  band.connect(true);
  assert(std::strncmp(band.input("00A14B\n"), "M1", 2));
  unsigned count = 0;
  for (unsigned n = 0; n < 31; n++) {
    Command x{'X', 0, u8(n)};
    put(x.data, band.session);
    assert(request(x) == (n < 4 ? Code::stale : Code::invalid));
    ++count;
    run(1);
  }
  intact();
  std::printf(
      "Framing · %u splits, 9 corruptions, %u unknown sizes, overflow, DTR and native recovery passed\n",
      unsigned(line.size()), count);
}
static void chunks() {
  Upload x;
  int order[] = {0, 1, 2, 3};
  int runs = 0;
  do {
    reset();
    assert(request(x.first) == Code::waiting);
    assert(request(x.first) == Code::waiting);
    for (int j : order) {
      assert(request(x.parts[j]) == Code::waiting);
      run(1);
      assert(request(x.parts[j]) == Code::waiting);
      run(1);
    }
    assert(request(x.commit) == Code::ready);
    assert(request(x.commit) == Code::ready);
    assert(request(tone()) == Code::busy);
    run(7);
    intact();
    run(1);
    assert(c.receipt().at == 16 && c.revision() == 2);
    assert(request(x.commit) == Code::applied);
    assert(request(x.first) == Code::applied);
    assert(m.song.clip[2][0].steps[24].key == 69);
    assert(request(tone(1)) == Code::conflict);
    assert(request(tone(2)) == Code::stale);
    assert(request(x.commit) == Code::stale);
    assert(request(tone(3, 2)) == Code::applied);
    assert(request(tone(3, 2)) == Code::applied && c.revision() == 3);
    runs++;
  } while (std::next_permutation(order, order + 4));
  for (unsigned k = 0; k < 4; k++) {
    reset();
    assert(request(x.first) == Code::waiting);
    for (unsigned i = 0; i < 4; i++)
      if (i != k) assert(request(x.parts[i]) == Code::waiting);
    assert(request(x.commit) == Code::missing);
    run(16);
    intact();
  }
  for (unsigned k = 0; k < 5; k++) {
    reset();
    assert(request(x.first) == Code::waiting);
    for (unsigned i = 0; i < k; i++)
      assert(request(x.parts[i]) == Code::waiting);
    band.connect(false);
    run(10);
    band.connect(true);
    assert(request(x.commit) == Code::stale);
    auto stale = tone();
    assert(request(stale) == Code::stale);
    run(6);
    assert(c.receipt().code == Code::missing);
    intact();
  }
  reset();
  assert(request(x.first) == Code::waiting);
  assert(request(x.parts[0]) == Code::waiting);
  auto y = x.parts[0];
  ++y.data[9];
  assert(request(y) == Code::conflict);
  intact();
  reset();
  assert(request(x.first) == Code::waiting);
  y.data[10] = 0;
  assert(request(y) == Code::invalid);
  intact();
  reset();
  Upload broken;
  broken.first.data[19] ^= 1;
  assert(broken.stage(c) == Code::invalid);
  intact();
  reset();
  Upload stale(1, 1, 2000);
  assert(request(stale.first) == Code::waiting);
  run(1000);
  assert(c.receipt().code == Code::missing);
  intact();
  reset();
  run(17);
  assert(request(x.first) == Code::late);
  intact();
  reset();
  assert(x.stage(c) == Code::ready);
  c.begin(17);
  assert(c.receipt().code == Code::late);
  intact();
  reset();
  assert(x.stage(c) == Code::ready);
  run(15);
  c.changed();
  run(1);
  assert(c.receipt().code == Code::stale && m.song.clip[2][0].steps[24].key == 72);
  reset();
  assert(x.stage(c) == Code::ready);
  m.recording = true;
  run(16);
  assert(c.receipt().code == Code::busy);
  intact();
  reset();
  assert(x.stage(c) == Code::ready);
  run(15);
  band.panic();
  run(3);
  assert(c.receipt().code == Code::panic && request(tone()) == Code::panic);
  for (auto sample : band.pcm)
    assert(!sample);
  intact();
  std::printf("Transfers · %d orders, duplicates, 4 missing parts, 5 detach points, conflicting part, "
              "invalid note, checksum, timeout, late, jump, stale, recording and Panic passed\n",
              runs);
}
static void credit() {
  reset();
  Mailbox pipe;
  pipe.session(701);
  Command q{'Q', 9, 6};
  put(q.data, 701);
  q.data[4] = 2;
  assert(pipe.post(q));
  assert(!pipe.post(tone()));
  pipe.step(c, 0);
  assert(!pipe.take(reply, 149));
  for (unsigned i = 1; i <= 128; i++) {
    run(1);
    pipe.step(c, i);
    assert(!pipe.post(tone()) && !pipe.take(reply, 0));
  }
  assert(pipe.take(reply, 150) && reply.n == 150);
  assert(!pipe.take(reply, 150));
  assert(pipe.post(tone()));
  pipe.session(702);
  pipe.step(c, 129);
  assert(!pipe.take(reply, 150) && m.song.strip[2].tone == 74);
  put(q.data, 702);
  assert(pipe.post(q));
  pipe.step(c, 130);
  pipe.session(703);
  assert(!pipe.take(reply, 150));
  Command t = tone();
  put(t.data, 703);
  assert(pipe.post(t));
  pipe.step(c, 131, true);
  assert(pipe.take(reply, 150) && m.song.strip[2].tone == 74);
  assert(pipe.post(t));
  pipe.step(c, 132);
  assert(pipe.take(reply, 150) && m.song.strip[2].tone == 100);
  assert(pipe.post(q));
  band.panic();
  run(1);
  assert(m.panic && band.block == 129);
  std::puts("Mailbox · 128 blocks without TX space, disconnect on each side, exclusive SHOW, retained "
            "Panic passed");
}
static void notes() {
  reset();
  m.input(0, 144, 62, 104);
  m.input(0, 176, 64, 127);
  run(2);
  auto holds = [](unsigned src) {
    return std::count_if(m.voice, m.voice + 16, [=](const auto &v) {
      return v.src == src && v.held && v.tr == 2 && v.key == 62;
    });
  };
  assert(holds(0) == 1 && holds(6) == 1);
  m.input(0, 128, 62, 0);
  Upload dense(1, 1, 16, 701, 32);
  assert(dense.stage(c) == Code::ready);
  run(14);
  assert(c.receipt().code == Code::applied);
  run(95);
  assert(holds(0) == 1 && holds(6) == 0);
  m.input(0, 176, 64, 0);
  run(1);
  assert(holds(0) == 0);
  run(4000 - 112);
  assert(band.attacks == 32 && band.releases == 32);
  reset();
  Console small(m, band.rack, true);
  small.session(701);
  assert(dense.stage(small) == Code::ready);
  small.begin(16);
  assert(small.receipt().code == Code::cpu);
  assert(small.revision() == 1);
  intact();
  Upload single(2, 1, 32);
  assert(single.stage(small) == Code::ready);
  small.begin(32);
  assert(small.revision() == 2);
  m.seq.stop();
  Upload stopped(3, 2, 64, 701, 32);
  assert(stopped.stage(small) == Code::ready);
  small.begin(64);
  assert(small.revision() == 3);
  std::puts("Live · dense publication, 32 paired gates, pedal over same-pitch overlap and constrained "
            "link policy passed");
}
int main() {
  lines();
  chunks();
  credit();
  notes();
}
