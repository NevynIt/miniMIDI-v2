#include "mm160.hpp"
#include <cassert>
#include <cstdio>

namespace {
using namespace mm160;
unsigned releases = 0;
void capture(void *, const mini::Output &o) {
  if (o.midi.off()) {
    assert(o.midi.a == 60 && o.frame == 30300);
    ++releases;
  }
}
void follow() {
  mini::Sequencer s({nullptr, capture});
  assert(s.tempo(120000) && s.pattern({0, 0}, {mini::bar * 2}));
  assert(s.add({0, 0}, {mini::step * 3, 12300 * 120, mini::Midi::note(60)}));
  auto check = [&](unsigned step, unsigned width, unsigned first) {
    auto p = position(s);
    assert(p.frame == s.transport().frame && p.steps == 32 && p.slot == 0);
    assert(p.step == step && p.beat == step / 4 && p.window(width, 12) == first);
    assert(p.window(32, 12) == 0 && p.window(40, 12) == 0);
    printf("view,%llu,%d,%u,%u,%u,%u,%u,%u\n", (unsigned long long)p.frame, p.playing, p.lap, p.step,
           p.beat, width, first, p.playing ? step - first : 0);
  };
  check(0, 4, 12);
  s.play();
  s.advance(23999);
  check(3, 4, 0);
  assert(s.voices() == 1);
  s.advance(1);
  check(4, 4, 4);
  check(4, 8, 0);
  s.advance(6301);
  assert(releases == 1 && !s.voices());
  for (unsigned i = 8; i < 32; i += 4) {
    s.advance(i * 6000 - s.transport().frame);
    check(i, 4, i);
    check(i, 8, i / 8 * 8);
  }
  s.advance(24000);
  check(0, 4, 0);
  assert(position(s).lap == 1);
  s.advance(1);
  check(0, 4, 0);
  assert(s.seek(29 * mini::step));
  check(29, 4, 28);
  assert(s.seek(6 * mini::step));
  check(6, 4, 4);
  assert(s.seek(12 * mini::step));
  check(12, 5, 10);
  s.pause();
  check(12, 4, 12);
  assert(s.seek(0));
  check(0, 4, 12);
  s.play();
  check(0, 4, 0);
  s.stop();
  check(0, 4, 12);
  assert(!position(s, 8).steps);
  assert(s.clear({0, 0}));
  // Selected instrument and held edit IDs stay with the view.
  assert(s.pattern({1, 1}, {mini::bar * 2}));
  int chain[] = {0, 1};
  assert(s.chain(1, chain, 2));
  s.play();
  s.advance(96000);
  auto p = position(s, 1);
  assert(p.steps == 32 && p.slot == 1 && p.step == 0);
  s.advance(1);
  assert(position(s, 1).slot == 1);
  s.stop();
  assert(s.pattern({0, 0}, {mini::step * 5, false}));
  s.play();
  s.advance(30000);
  assert(position(s).step == 4 && !position(s).playing);
}

void midiTake() {
  struct Log {
    mini::Output row[8];
    unsigned count = 0;
  } log{};
  mini::Sequencer s({&log, [](void *ctx, const mini::Output &o) {
                       auto &l = *static_cast<Log *>(ctx);
                       assert(l.count < 8);
                       l.row[l.count++] = o;
                     }});
  assert(s.tempo(120000));
  s.play();
  assert(s.overdub(0));
  s.advance(417);
  assert(s.input(mini::Input::Record, {0x90, 64, 83}));
  s.advance(316);
  assert(s.input(mini::Input::Record, {0xb0, 74, 101}));
  assert(s.input(mini::Input::Record, {0x80, 64, 45}));
  s.endTake();
  assert(!log.count);
  mini::Row row;
  assert(s.row(1, row) && row.event.midi.status == 0xb0);
  row.event.midi.b = 76;
  assert(s.update(row.id, row.event));
  s.advance(96000);
  assert(log.count == 1);
  s.advance(1);
  assert(log.count == 3);
  assert(log.row[0].frame == 96417 && log.row[0].midi.b == 83);
  assert(log.row[1].frame == 96733 && log.row[1].midi.b == 76);
  assert(log.row[2].frame == 96733 && log.row[2].midi.status == 128 && log.row[2].midi.b == 45);
  puts("MIDI capture, edit, literal release, equal-frame ordering OK");
}

void sync() {
  mini::Sequencer s;
  assert(s.tempo(100000));
  auto signal = [&](uint8_t status) { assert(s.input(mini::Input::Clock, {status, 0, 0, 0})); };
  signal(250);
  for (int i = 0; i < 36; i++) {
    signal(248);
    s.advance(1000);
  }
  assert(s.transport().clock == mini::Clock::Following && s.transport().milliBpm == 120000);
  s.advance(7200);
  assert(s.transport().clock == mini::Clock::Freewheel);
  for (int i = 0; i < 8; i++) {
    signal(248);
    s.advance(1000);
  }
  assert(s.transport().clock == mini::Clock::Following);
  signal(252);
  auto previous = position(s);
  assert(!previous.playing && previous.window(4, 8) == 8);
  s.advance(253);
  signal(251);
  assert(position(s).tick == previous.tick && position(s).playing);
  signal(250);
  assert(position(s).tick == 0 && position(s).frame == previous.frame + 253);
  printf("clock,24 PPQN,100->120 BPM,freewheel,relocked,stop,continue,start\n");
}

struct Memory {
  uint8_t bytes[3][4][pageBytes]{};
  bool failWrite = false, failSync = false, failRead = false;
  Store store() {
    return {this, 4,
            [](void *p, uint32_t id, uint32_t n, uint8_t *b) {
              auto &m = *static_cast<Memory *>(p);
              if (m.failRead) return false;
              std::memcpy(b, m.bytes[id - 1][n], pageBytes);
              return true;
            },
            [](void *p, uint32_t id, uint32_t n, const uint8_t *b) {
              auto &m = *static_cast<Memory *>(p);
              if (m.failWrite) return false;
              std::memcpy(m.bytes[id - 1][n], b, pageBytes);
              return true;
            },
            [](void *p, uint32_t) { return !static_cast<Memory *>(p)->failSync; }};
  }
};
void storage() {
  Memory m;
  Tape<1> t(m.store());
  constexpr int n = 1441;
  Manifest saved{}, before{};
  auto replay = [&](int factor) {
    assert(t.play() == Status::ok);
    for (int i = 0; i < 2 * n; i++) {
      if (!(i % n % 480)) assert(t.service(3) == Status::ok);
      auto x = t.tick({});
      assert(x.l == i % n * factor && x.r == -(i % n) * factor && t.fault() == Status::ok);
    }
    t.stop();
  };
  assert(t.record(1, 1921) == Status::length);
  assert(t.record(1, n) == Status::ok);
  assert(t.save(saved) == Status::busy);
  for (int i = 0; i < n; i++) {
    t.tick({int16_t(i * 2), int16_t(-i * 2)});
    assert(t.service(3) == Status::ok);
  }
  assert(t.save(before) == Status::ok);
  assert(t.overdub(1) == Status::conflict);
  assert(t.overdub(2, 10001) == Status::feedback);
  t.tick({});
  assert(t.overdub(2) == Status::phase);
  t.stop();
  replay(2);
  assert(t.play() == Status::ok && t.service() == Status::ok);
  for (int i = 0; i < 481; i++)
    t.tick({});
  assert(t.fault() == Status::starved && !t.active());
  replay(2);
  assert(t.play() == Status::ok && t.service() == Status::ok);
  assert(t.overdub(2) == Status::ok);
  for (int i = 0; i < 481; i++)
    t.tick({});
  assert(t.fault() == Status::full && t.take() == 1);
  replay(2);
  for (int mode = 0; mode < 5; mode++) {
    assert(t.play() == Status::ok && t.service() == Status::ok);
    assert(t.overdub(2, 5000) == Status::ok);
    m.failRead = mode == 0;
    m.failWrite = mode == 1;
    m.failSync = mode == 2;
    for (int i = 0; i < n; i++) {
      t.tick({int16_t(i * 2), int16_t(-i * 2)});
      if (mode == 3 && i == 661) {
        t.stop();
        break;
      }
      if (t.service(4) != Status::ok) break;
    }
    m.failRead = m.failWrite = m.failSync = false;
    const Status expected[] = {Status::read, Status::write, Status::sync, Status::ok, Status::ok};
    assert(t.fault() == expected[mode]);
    if (mode < 4) {
      assert(!t.active() && t.take() == 1);
      replay(2);
    }
  }
  assert(t.take() == 2 && t.previous() == 1 && t.save(saved) == Status::ok);
  t.stop();
  replay(3);
  saved.bytes[9] ^= 1;
  assert(t.restore(saved) == Status::corrupt);
  saved.bytes[9] ^= 1;
  m.bytes[0][3][4] ^= 1;
  assert(t.restore(before) == Status::corrupt && t.undo() == Status::corrupt && t.take() == 2);
  m.bytes[0][3][4] ^= 1;
  assert(t.undo() == Status::ok);
  replay(2);
  assert(t.restore(saved) == Status::ok);
  replay(3);
  assert(t.play() == Status::ok && t.service() == Status::ok);
  assert(t.overdub(3) == Status::ok);
  t.tick({});
  auto hot = t.tick({32767, -32768});
  assert(hot.l == 32767 && hot.r == -32768 && t.clipped() == 2);
  t.stop();
  replay(3);
  // One sample beyond the opening cache requires a committed page.
  Tape<1> slow(m.store());
  assert(slow.record(3, 481) == Status::ok);
  for (unsigned i = 0; i < 480; i++)
    slow.tick({1, -1});
  assert(slow.service() == Status::ok);
  slow.tick({2, -2});
  for (unsigned i = 0; i < 480; i++)
    assert(slow.tick({}).l == 1);
  slow.tick({});
  assert(slow.fault() == Status::starved && slow.take() == 0);
  printf("storage,partial page,unity,50%%,undo,clip,starved,full,read,write,sync,stop,CRC OK\n");
  printf("bytes,seq=%zu,tape1=%zu,tape2=%zu,tape8=%zu\n", sizeof(mini::Sequencer), sizeof(Tape<1>),
         sizeof(Tape<2>), sizeof(Tape<8>));
}
} // namespace
int main() {
  follow();
  sync();
  midiTake();
  storage();
}
