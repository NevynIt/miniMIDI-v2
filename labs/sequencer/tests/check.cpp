#include "../examples/delta.hpp"
#include "mini/sequencer.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <utility>
#include <vector>
using namespace mini;
#define CHECK(q)                                                                                       \
  do {                                                                                                 \
    if (!(q)) {                                                                                        \
      fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #q);                                          \
      std::exit(2);                                                                                    \
    }                                                                                                  \
    ++checks;                                                                                          \
  } while (false)
int checks = 0;
std::vector<Output> logbook;
std::vector<Notice> notices;
Sink sink{nullptr, [](void *, const Output &o) { logbook.push_back(o); },
          [](void *, Notice n) { notices.push_back(n); }};
Sequencer seq(sink);
Target A{0, 0}, B{0, 1};
void fresh() {
  seq.reset(42);
  logbook.clear();
  notices.clear();
}
Event note(int key = 60, Tick at = 0, Tick gate = step) {
  return {at, gate, Midi::note(key)};
}
void expect(size_t i, Frame at, int pitch, bool on) {
  CHECK(logbook.size() > i);
  auto &a = logbook[i];
  if (a.frame != at || a.midi.a != pitch || a.midi.on() != on)
    fprintf(stderr, "event %zu expected %llu/%d/%d got %llu/%d/%d\n", i, (unsigned long long)at, pitch,
            on, (unsigned long long)a.frame, a.midi.a, a.midi.on());
  CHECK(a.frame == at && a.midi.a == pitch && a.midi.on() == on);
}
void atlas() {
  using namespace std;
  struct Ref {
    int frame, on, source, key, v;
  };
  vector<Ref> rows;
  auto *f = fopen("fixtures/atlas-prism.csv", "r");
  CHECK(f);
  char line[132];
  CHECK(fgets(line, sizeof line, f));
  while (fgets(line, sizeof line, f)) {
    Ref r;
    char type[8];
    CHECK(sscanf(line, "%d,%7[^,],%d,1,%d,%d", &r.frame, type, &r.source, &r.key, &r.v) == 5);
    r.on = type[1] == 'n';
    rows.push_back(r);
  }
  fclose(f);
  CHECK(rows.size() == 184);
  for (int window : {1, 48, 64, 127, 128, 512, 8191, 691200}) {
    fresh();
    CHECK(seq.tempo(100000));
    Pattern p;
    p.length = 6 * bar;
    CHECK(seq.pattern(A, p));
    for (auto r : rows)
      CHECK(seq.add(A, {r.frame * 100, 0, Midi::note(r.key, r.v, 0, r.source)}));
    seq.play();
    for (int i = 0; i < 691200; i += window)
      seq.advance(min(window, 691200 - i));
    CHECK(seq.voices() == 0);
    CHECK(logbook.size() == 184);
    for (size_t i = 0; i < rows.size(); ++i) {
      const auto &r = rows[i];
      expect(i, r.frame, r.key, r.on);
      CHECK(logbook[i].midi.source == r.source && logbook[i].midi.b == r.v);
    }
  }
  puts("Atlas: 184 events, eight window sizes, frame-for-frame");
}
void cursor() {
  // Compare the same notes with and without a deliberately unordered silent
  // row. The second version always uses the unrestricted search.
  auto run = [](bool full) {
    fresh();
    Id ids[32];
    for (int i = 0; i < 32; ++i) {
      auto e = note(45 + i, step * (i / 2), step / 3);
      if (i % 5 == 0) e.every = 2;
      if (i % 7 == 0) e.chance = 50;
      ids[i] = seq.add(A, e).id;
      CHECK(ids[i]);
    }
    if (full) {
      auto silent = note(127, 0);
      silent.chance = 0;
      CHECK(seq.add(A, silent));
    }
    seq.play();
    for (int i = 0; i < 90; ++i) {
      if (i == 9) CHECK(seq.update(ids[25], note(70, 5 * step)));
      if (i == 13) CHECK(seq.update(ids[25], note(70, 12 * step)));
      if (i == 20) CHECK(seq.erase(ids[0]));
      if (i == 28) CHECK(seq.seek(2 * step));
      if (i == 35 || i == 76) {
        Mix m;
        if (i == 35) m.direction = Direction::Pendulum;
        CHECK(seq.mix(0, m));
      }
      Preview preview;
      if (seq.preview(0, preview)) CHECK(preview.id > 0);
      seq.advance(i % 2 ? 7501 : 4499);
    }
    return logbook;
  };
  auto indexed = run(false);
  auto scanned = run(true);
  CHECK(indexed.size() == scanned.size() && !indexed.empty());
  for (size_t i = 0; i < indexed.size(); ++i) {
    auto &a = indexed[i];
    auto &b = scanned[i];
    CHECK(a.frame == b.frame && a.midi.status == b.midi.status && a.midi.a == b.midi.a &&
          a.midi.b == b.midi.b);
  }
}
void ordered() {
  for (int n : {1, 24, 48, 64}) {
    fresh();
    InputEvent inputs[] = {
        {4, Input::Monitor, Midi::note(60, 101)},     {8, Input::Monitor, Midi::cc(74, 32)},
        {20, Input::Monitor, Midi::cc(74, 96, 0, 1)}, {24, Input::Monitor, Midi::note(60, 0)},
        {24, Input::Monitor, Midi::note(60, 101)},    {40, Input::Monitor, Midi::cc(74, 48, 0, 2)},
        {48, Input::Monitor, Midi::note(60, 0)}};
    int i = 0;
    for (unsigned b = 0; b < 64; b += n) {
      auto j = i;
      while (i < 7 && inputs[i].frame < b + n)
        i++;
      CHECK(seq.process(b + n, inputs + j, i - j));
    }
    CHECK(logbook.size() == 7 && seq.voices() == 0);
    for (i = 0; i < 7; i++) {
      auto &m = inputs[i].midi;
      expect(i, inputs[i].frame, m.a, m.on());
      CHECK(logbook[i].midi.b == m.b);
    }
  }
  fresh();
  seq.play();
  seq.advance(4);
  CHECK(seq.input(Input::Arp, Midi::note(60)));
  seq.advance(5996);
  seq.input(Input::Arp, Midi::note(60, 0));
  seq.input(Input::Arp, Midi::note(64));
  seq.advance(1);
  expect(0, 6000, 64, true);
  seq.stop();
  seq.advance(6000);
  CHECK(seq.voices() == 0);
  fresh();
  CHECK(seq.input(Input::Arp, Midi::note(60)));
  seq.input(Input::Arp, Midi::note(64));
  seq.advance(6001);
  expect(0, 0, 60, true);
  expect(2, 6000, 64, true);
  CHECK(!seq.transport().playing);
}
void transport() {
  fresh();
  auto edit = seq.add(A, note(50, 3 * beat));
  seq.play();
  seq.advance(31000);
  CHECK(seq.update(edit.id, note(50, 2 * beat)));
  seq.advance(17001);
  expect(0, 48000, 50, true);
  seq.advance(96000 - 48001);
  seq.advance(30000);
  CHECK(seq.update(edit.id, note(50, 0)));
  seq.advance(66000);
  CHECK(logbook.size() == 2);
  seq.advance(1);
  expect(2, 192000, 50, true);
  seq.pause();
  auto pos = seq.transport().position;
  seq.advance(8000);
  CHECK(seq.transport().position == pos);
  seq.play();
  seq.advance(2);
  CHECK(logbook.size() == 4);
  CHECK(seq.seek(0));
  seq.advance(1);
  expect(4, 200003, 50, true);
  fresh();
  CHECK(seq.add(A, note(60)));
  CHECK(seq.add(A, note(62, beat)));
  seq.play();
  seq.advance(12000);
  seq.tempo(60000);
  seq.advance(24001);
  expect(2, 36000, 62, true);
  auto q = seq.request({Op::Send, A, When::AtFrame, 49999, Midi::cc(10, 45)});
  CHECK(q.status == Status::Queued && seq.pending() == 1);
  CHECK(seq.cancel(q.id).status == Status::Cancelled);
  CHECK(!seq.pending());
  seq.request({Op::Stop, A, When::AtFrame, 40000});
  seq.advance(64000);
  CHECK(!seq.transport().playing);
  CHECK(logbook.size() == 4 && seq.voices() == 0);
  CHECK(seq.request({Op::Send, A, When::AtFrame, 42, Midi::cc(74, 32)}));
  CHECK(seq.stats().late == 1 && seq.stats().maxLate == 99959);
}
void spill() {
  fresh();
  Mix m;
  m.echoes = 2;
  CHECK(seq.mix(0, m));
  CHECK(seq.add(A, note(60)));
  CHECK(seq.add(A, note(61, step)));
  seq.play();
  seq.advance(1);
  seq.stop();
  seq.advance(38000);
  CHECK(logbook.size() == 6);
  CHECK(!seq.voices());
  for (int i = 0; i < 3; i++) {
    expect(i * 2, i * 12000, 60, true);
    expect(i * 2 + 1, i * 12000 + 6000, 60, false);
  }
  fresh();
  CHECK(seq.add(A, {0, 0, Midi::note(60)}));
  seq.play();
  seq.advance(288000);
  seq.stop();
  seq.advance(50000);
  CHECK(logbook.size() == 3);
  seq.panic();
  CHECK(seq.voices() == 0);
  fresh();
  seq.add(A, {0, 0, Midi::note(60)});
  seq.add(A, {beat, 0, Midi::note(60, 0)});
  seq.play();
  seq.advance(1);
  seq.stop();
  seq.advance(24000);
  CHECK(seq.voices() == 0);
  expect(1, 24000, 60, false);
  fresh();
  seq.add(A, note(60, bar - step, beat));
  seq.play();
  seq.advance(120000);
  expect(0, 90000, 60, true);
  expect(1, 114000, 60, false);
  // An uncommitted attack at 40 is still suppressible by Stop at 8.
  fresh();
  seq.add(A, note(60, 40 * 120));
  seq.request({Op::Stop, A, When::AtFrame, 8});
  seq.play();
  seq.advance(64);
  CHECK(logbook.empty());
}
void arrange() {
  fresh();
  Pattern p;
  p.length = 2 * bar;
  seq.pattern(A, p);
  seq.add(A, note(60));
  seq.add(B, note(61));
  seq.add({0, 2}, note(62));
  seq.play();
  seq.advance(10000);
  auto b = seq.request({Op::Launch, B, When::NextBar});
  CHECK(b.status == Status::Queued);
  seq.request({Op::Launch, {0, 2}, When::NextBar});
  CHECK(seq.stats().cancelled == 1 && seq.pending() == 1 && seq.head(0).pending == 2);
  seq.advance(86001);
  expect(2, 96000, 62, true);
  int chain[] = {0, 1};
  CHECK(seq.chain(0, chain, 2));
  logbook.clear();
  seq.advance(288001);
  expect(0, 96001, 60, true);
  expect(1, 102000, 62, false);
  expect(3, 288001, 61, true);
  expect(5, 384001, 60, true);
  CHECK(seq.copy(A, B));
  CHECK(seq.clear(A));
  CHECK(seq.rows() == 2);
  fresh();
  p.length = 7 * beat;
  seq.pattern({1, 0}, p);
  Scene s{{1, keep, halt, keep, keep, keep, keep, keep}};
  seq.scene(3, s);
  seq.play();
  seq.advance(1000);
  seq.request({Op::Scene, {0, 3}, When::NextBar});
  seq.advance(95001);
  CHECK(seq.head(0).slot == 1 && seq.head(1).position == bar + 120 && !seq.head(2).enabled);
  seq.markOne();
  CHECK(seq.transport().position == 2 * bar && seq.head(1).position == bar + 120);
  fresh();
  p.length = beat;
  p.loop = false;
  seq.pattern(A, p);
  seq.add(A, note());
  seq.play();
  seq.advance(96000);
  CHECK(logbook.size() == 2 && !seq.head(0).enabled);
}
void capture() {
  fresh();
  seq.play();
  seq.advance(192000);
  seq.input(Input::Record, Midi::note(60));
  seq.advance(12000);
  seq.input(Input::Record, Midi::note(60, 0));
  seq.advance(84000);
  seq.input(Input::Record, Midi::cc(64, 127));
  seq.advance(96000);
  seq.input(Input::Record, Midi::note(74));
  seq.advance(100);
  CHECK(seq.capture(A, false));
  CHECK(seq.rows() == 3 && seq.pattern(A).length == 2 * bar);
  seq.advance(500);
  CHECK(logbook.empty());
  CHECK(seq.request({Op::Launch, A, When::NextBar}));
  seq.advance(96000);
  expect(0, 480000, 60, true);
  seq.advance(96000);
  expect(1, 492000, 60, false);
  CHECK(logbook[2].midi.status == 176);
  fresh();
  auto kick = seq.add(A, note(36));
  seq.play();
  seq.input(Input::Record, Midi::note(42));
  seq.advance(96000);
  seq.input(Input::Record, Midi::note(39));
  seq.advance(96000);
  CHECK(seq.capture(A));
  CHECK(seq.rows() == 3 && seq.passes() == 2);
  Pass h, c;
  seq.pass(0, h);
  seq.pass(1, c);
  CHECK(h.group == c.group && h.id != c.id);
  logbook.clear();
  seq.advance(1);
  CHECK(logbook.size() == 3);
  expect(0, 192000, 36, true);
  seq.mutePass(h.id, true);
  seq.advance(96000);
  expect(4, 288000, 36, true);
  expect(5, 288000, 39, true);
  CHECK(seq.capture(B));
  CHECK(seq.pattern(B).length == 2 * bar);
  CHECK(seq.update(kick.id, note(35)));
  CHECK(seq.undo(A));
  CHECK(seq.rows() == 2 && seq.passes() == 1);
  CHECK(!seq.mutePass(h.id, false));
  Row r;
  seq.row(0, r);
  CHECK(r.event.midi.a == 35);
  seq.advance(96000);
  CHECK(seq.head(0).slot == 1);
  fresh();
  seq.play();
  seq.advance(1);
  CHECK(seq.overdub(0));
  for (int i = 0; i < 3; ++i) {
    seq.input(Input::Record, Midi::note(36 + i));
    seq.advance(96000);
    CHECK(logbook.size() == size_t(i * (i + 1) / 2));
  }
  seq.endTake();
  CHECK(seq.passes() == 3);
  seq.advance(1);
  CHECK(logbook.size() == 6);
  CHECK(seq.undo(A));
  CHECK(!seq.rows());
}
void freeClock() {
  fresh();
  CHECK(seq.beginFree(A));
  seq.input(Input::Record, Midi::note(60));
  seq.advance(24000);
  seq.input(Input::Record, Midi::note(60, 0));
  seq.advance(230400 - 24000);
  CHECK(seq.closeFree());
  seq.advance(1);
  expect(0, 230400, 60, true);
  CHECK(seq.beats(A, 8));
  seq.advance(230400);
  expect(2, 460800, 60, true);
  CHECK(seq.request({Op::Sync, A, When::NextBar}));
  seq.advance(60000);
  CHECK(seq.pattern(A).freeFrames == 0 && seq.voices() == 1);
  expect(4, 518400, 60, true);
  fresh();
  seq.play();
  for (int i = 0; i < 16; ++i) {
    seq.input(Input::Clock, {248});
    seq.advance(1000);
  }
  CHECK(seq.transport().clock == Clock::Following);
  seq.advance(9000);
  CHECK(seq.transport().clock == Clock::Freewheel);
  auto pos = seq.transport().position;
  for (int i = 0; i < 100; ++i) {
    seq.input(Input::Clock, {248});
    seq.advance(1200);
  }
  CHECK(seq.transport().clock == Clock::Following && seq.transport().milliBpm == 100000);
  CHECK(seq.transport().position > pos);
}
void limits() {
  fresh();
  for (int i = 0; i < maxRows; ++i)
    CHECK(seq.add(A, note(60)));
  CHECK(!seq.add(A, note()));
  seq.play();
  seq.advance(1);
  CHECK(seq.scheduled() == queueSize && seq.stats().overflow);
  seq.stop();
  seq.advance(12000);
  CHECK(seq.scheduled() == 0 && seq.voices() == 0);
  fresh();
  for (int i = 0; i < maxRequests; i++)
    CHECK(seq.request({Op::Send, A, When::AtFrame, 100, Midi::cc(74, i)}));
  CHECK(!seq.request({Op::Send, A, When::AtFrame, 101, Midi::cc(74, 1)}));
  seq.advance(101);
  CHECK(logbook.size() == maxRequests);
  fresh();
  seq.play();
  for (int i = 0; i < 800; i++)
    seq.input(Input::Record, Midi::cc(74, 50));
  seq.advance(192000);
  CHECK(seq.capture(A).status == Status::HistoryLost);
  CHECK(!seq.rows());
}
void expression() {
  fresh();
  Pattern p;
  p.curve.enabled = true;
  p.curve.values[1] = 100;
  CHECK(seq.pattern(A, p));
  CHECK(seq.add(A, {0, step, Midi::note(45, 76, 3, 2), 100, 3}));
  CHECK(seq.add(A, {step, step, Midi::note(47), 0}));
  CHECK(seq.add(A, {step * 2, step, Midi::note(48), 100, 1, 3}));
  Mix m;
  m.velocity = 150;
  m.transpose = 12;
  seq.mix(0, m);
  seq.play();
  seq.advance(3 * 96000);
  int cc = 0, rolls = 0, onThird = 0;
  for (auto &o : logbook) {
    if (o.port == Port::Control) {
      CHECK(o.midi.a == 74 && o.frame == Frame(1500 * cc));
      if (cc < 5) CHECK(o.midi.b == cc * 25);
      ++cc;
    } else if (o.midi.on()) {
      if (o.midi.a == 60) {
        ++onThird;
        CHECK(o.frame == 204000);
      } else {
        CHECK(o.midi.a == 57 && o.midi.b == 114 && o.midi.source == 2);
        CHECK(o.frame % 96000 == Frame(rolls % 3 * 2000));
        rolls++;
      }
    }
  }
  CHECK(cc == 192 && rolls == 9 && onThird == 1 && !seq.voices());
  fresh();
  m = {};
  m.direction = Direction::Pendulum;
  m.speed = 1;
  seq.mix(0, m);
  CHECK(seq.add(A, note(62, step)));
  seq.play();
  seq.advance(96000);
  expect(0, 3000, 62, true);
  expect(2, 90000, 62, true);
  fresh();
  m = {};
  m.swing = 50;
  seq.mix(0, m);
  seq.add(A, note(40, step));
  seq.add(A, {step + 20, 0, Midi::cc(74, 70)});
  seq.add(A, {bar - 120, 0, Midi::cc(74, 10)});
  seq.play();
  seq.advance(96000);
  CHECK(logbook.size() == 4 && logbook[0].frame == 6001 && logbook.back().frame == 95999);
  expect(1, 9000, 40, true);
}
void handoff() {
  fresh();
  seq.play();
  seq.request({Op::Overdub, A, When::NextBar});
  InputEvent in[] = {{96000, Input::Record, Midi::note(45)}, {96111, Input::Record, Midi::note(45, 0)}};
  CHECK(seq.process(96112, in, 2));
  CHECK(seq.passes() == 1 && seq.rows() == 2 && logbook.empty());
  seq.endTake();
  Pass pass;
  seq.pass(0, pass);
  CHECK(seq.mutePass(pass.id, true) && seq.mutePass(pass.id, true));
  seq.advance(96000);
  CHECK(logbook.empty());
  CHECK(seq.mutePass(pass.id, false));
  seq.advance(96000);
  expect(0, 288000, 45, true);
  expect(1, 288111, 45, false);
  // A second pass must never double the original key-up when undone.
  seq.overdub(0);
  seq.input(Input::Record, Midi::cc(11, 99));
  seq.endTake();
  seq.advance(96000 - 111);
  CHECK(seq.undo(A));
  seq.advance(112);
  CHECK(logbook.size() == 4 && !seq.voices());
  fresh();
  seq.play();
  seq.advance(1000);
  CHECK(seq.request({Op::Cue, A, When::NextBar, 0, Midi::cc(1, 127), 431}));
  CHECK(seq.request({Op::One, A, When::AtFrame, 5000}));
  seq.advance(5001);
  CHECK(logbook.size() == 1 && logbook[0].port == Port::Cue && logbook[0].frame == 5000 &&
        logbook[0].id == 431);
  fresh();
  for (int cable = 0; cable < 3; cable++) {
    seq.reset();
    Mix m;
    m.echoes = 2;
    seq.mix(0, m);
    seq.play();
    seq.add(A, note());
    seq.advance(1);
    seq.stop();
    seq.advance(90000);
    // Recording stays attached. The output client alone chooses its cable.
    int first = 0, second = 0;
    CHECK(logbook.size() == 6);
    for (auto &o : logbook) {
      if (o.frame == 0 || cable == 0)
        first++;
      else if (cable == 2)
        second++;
    }
    CHECK(first == (cable == 0 ? 6 : 1) && second == (cable == 2 ? 5 : 0));
    logbook.clear();
  }
  fresh();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  seq.play();
  CHECK(seq.input(Input::Arp, Midi::note(60)));
  // A running transport quantizes the changed chord to the next subdivision.
  seq.advance(5988);
  logbook.clear();
  InputEvent change[] = {{6024, Input::Arp, Midi::note(60, 0)}, {6024, Input::Arp, Midi::note(69)}};
  CHECK(seq.process(6036, change, 2));
  expect(0, 6000, 60, true);
  seq.advance(6000);
  expect(2, 12000, 69, true);
}
void periods() {
  fresh();
  constexpr Frame span = 230401;
  seq.beginFree(A);
  seq.input(Input::Record, Midi::note(65));
  seq.advance(777);
  seq.input(Input::Record, Midi::note(65, 0));
  seq.advance(span - 777);
  seq.closeFree();
  seq.advance(17000);
  CHECK(seq.beats(A, 8));
  seq.tempo(178301);
  seq.advance(span * 100);
  CHECK(logbook.size() == 202);
  for (unsigned i = 0; i < 101; i++) {
    expect(i * 2, span * (i + 1), 65, true);
    CHECK(logbook[i * 2 + 1].frame == span * (i + 1) + 777 ||
          logbook[i * 2 + 1].frame == span * (i + 1) + 778);
  }
  fresh();
  seq.beginFree(A);
  seq.input(Input::Record, Midi::cc(74, 64));
  seq.advance(230400);
  seq.closeFree();
  seq.advance(32000);
  CHECK(seq.beats(A, 8, true));
  CHECK(!seq.pattern(A).freeFrames && seq.transport().milliBpm == 100000);
  CHECK(seq.transport().position == seq.head(0).position);
  fresh();
  Pattern shortLoop;
  shortLoop.length = beat * 3;
  seq.pattern(A, shortLoop);
  seq.add(A, note(62));
  seq.add({1, 0}, note(64));
  seq.play();
  seq.advance(12 * 24000 + 1);
  CHECK(logbook.size() == 16);
  expect(14, 288000, 62, true);
  expect(15, 288000, 64, true);
}

void jumps() {
  constexpr Tick nine = 8 * bar;
  constexpr Frame start = 96000; // bar 2 at 120 BPM
  fresh();
  Pattern p;
  p.length = 12 * bar;
  CHECK(seq.pattern(A, p));
  CHECK(seq.add(A, {0, 0, Midi::note(50)}));
  CHECK(seq.add(A, {bar + beat, 0, Midi::note(50, 0)}));
  CHECK(seq.add(A, {nine - 1, 0, Midi::cc(7, 1)}));
  CHECK(seq.add(A, {nine, 0, Midi::cc(7, 2)}));
  CHECK(seq.add(A, {nine + 1, 0, Midi::cc(7, 3)}));
  CHECK(seq.request({Op::Cue, A, When::NextBar, 0, Midi::cc(1, 100), 101}));
  CHECK(seq.request({Op::Cue, A, When::AtPosition, 0, Midi::cc(1, 101), 102, nine}));
  CHECK(seq.request({Op::Cue, A, When::AtPosition, 0, Midi::cc(1, 102), 103, nine + beat}));
  CHECK(seq.request({Op::Send, A, When::AtFrame, start + 7, Midi::cc(74, 77), 104}));
  seq.play();
  seq.advance(start);
  CHECK(logbook.size() == 1 && seq.voices() == 1 && !seq.scheduled());
  // SPP = 128 sixteenths. The old downbeat is still unserved at this frame.
  CHECK(seq.input(Input::Clock, {242, 0, 1}));
  CHECK(seq.transport().position == nine && seq.transport().frame == start);
  CHECK(seq.transport().run == 1 && seq.transport().playing && seq.voices() == 1);
  CHECK(logbook.size() == 1 && !seq.scheduled() && seq.pending() == 3);
  CHECK(notices.back().result.status == Status::Cancelled && notices.back().result.id == 101);
  seq.advance(0);
  CHECK(logbook.size() == 1);
  seq.advance(1);
  CHECK(logbook.size() == 3 && logbook[1].id == 102 && logbook[1].port == Port::Cue);
  CHECK(logbook[2].midi.b == 2 && logbook[2].frame == start && logbook[2].position == nine);
  seq.advance(24000);
  CHECK(logbook.size() == 6 && logbook[3].midi.b == 3 && logbook[3].frame == start + 1);
  CHECK(logbook[4].id == 104 && logbook[4].frame == start + 7);
  CHECK(logbook[5].id == 103 && logbook[5].frame == start + 24000);
  CHECK(!seq.pending() && seq.voices() == 1 && !seq.scheduled());
  // One-shot requests stay consumed. Only the final unserviced landing can sound.
  for (int i = 0; i < 3; ++i) {
    CHECK(seq.seek(nine - 1) && seq.seek(nine) && seq.seek(nine));
    seq.advance(1);
    CHECK(logbook.size() == size_t(7 + i) && logbook.back().midi.b == 2);
  }
  CHECK(seq.seek(nine + 2));
  seq.advance(24001);
  CHECK(logbook.size() == 9 && seq.voices() == 1);
  seq.stop();
  CHECK(!seq.scheduled() && seq.voices() == 1); // Stop cannot rediscover the skipped release
  seq.panic();
  CHECK(!seq.voices() && !seq.scheduled());
  expect(9, seq.transport().frame, 50, false);

  // Previously committed gate + echoes keep their elapsed time across either direction.
  fresh();
  Mix m;
  m.echoes = 2;
  CHECK(seq.mix(0, m) && seq.input(Input::Echo, Midi::note(61)));
  seq.play();
  seq.advance(3000);
  CHECK(seq.seek(nine) && seq.scheduled() == 5);
  seq.advance(10000);
  CHECK(seq.seek(beat) && seq.scheduled() == 3);
  seq.advance(24000);
  CHECK(logbook.size() == 6 && !seq.voices() && !seq.scheduled());
  for (int i = 0; i < 3; ++i) {
    expect(2 * i, i * 12000, 61, true);
    expect(2 * i + 1, i * 12000 + 6000, 61, false);
  }

  // Do not wrap a one-shot or sample a curve just because we landed between its points.
  fresh();
  p = {};
  p.loop = false;
  CHECK(seq.pattern(A, p) && seq.add(A, note(70)));
  p.loop = true;
  p.curve.enabled = true;
  p.curve.linear = false;
  p.curve.values[1] = 87;
  CHECK(seq.pattern({1, 0}, p));
  CHECK(seq.seek(nine));
  seq.play();
  seq.advance(1);
  CHECK(logbook.size() == 1 && logbook[0].port == Port::Control);
  CHECK(seq.seek(nine + step / 2));
  seq.advance(3000);
  CHECK(logbook.size() == 1);
  seq.advance(1);
  CHECK(logbook.size() == 2 && logbook.back().midi.b == 87);
}

void liveJump() {
  // The receiving instrument already accepted a note. Its own output latency
  // can put the audible attack on the far side of the jump.
  fresh();
  constexpr Frame latency = 48;
  CHECK(seq.add(A, note(72, bar - 120)));
  seq.play();
  seq.advance(96000);
  CHECK(logbook.size() == 1 && logbook.front().frame == 95999);
  const Output accepted = logbook.front();
  CHECK(seq.seek(8 * bar));
  seq.advance(latency);
  CHECK(accepted.frame + latency == seq.transport().frame - 1);
  CHECK(logbook.size() == 1 && seq.voices() == 1);
  seq.advance(6000);
  expect(1, 101999, 72, false);

  // Preserve a running overdub, its group, and the two actually played bars of history.
  fresh();
  seq.play();
  CHECK(seq.overdub(0));
  CHECK(seq.input(Input::Record, Midi::note(55)));
  seq.advance(96000);
  CHECK(seq.seek(8 * bar));
  CHECK(seq.transport().recorder == 0);
  seq.advance(12000);
  CHECK(seq.input(Input::Record, Midi::note(55, 0)));
  seq.endTake();
  CHECK(seq.capture(B, false).status == Status::TooShort);
  seq.advance(84000);
  CHECK(seq.capture(B, false) && seq.rows() == 4);
  Row row;
  CHECK(seq.row(2, row) && row.event.at == 0 && row.event.midi.on());
  CHECK(seq.row(3, row) && row.event.at == bar + step * 2 && row.event.midi.off());
  CHECK(seq.undo(A) && seq.rows() == 2);

  // A free track and a live key keep their own time, even while the transport is paused.
  fresh();
  Pattern p;
  p.freeFrames = 48000;
  CHECK(seq.pattern(A, p) && seq.add(A, note(69, beat)));
  seq.play();
  seq.advance(4000);
  auto before = seq.head(0);
  seq.pause();
  CHECK(seq.input(Input::Arp, Midi::note(66), 1));
  CHECK(seq.seek(8 * bar + 1));
  CHECK(seq.head(0).position == before.position && seq.transport().paused);
  seq.advance(100);
  expect(0, 4000, 66, true);
  CHECK(seq.input(Input::Arp, Midi::note(66, 0), 1));
  seq.play();
  seq.advance(8001);
  expect(2, 12100, 69, true);
}

void clockAndPositions() {
  fresh();
  seq.play();
  CHECK(seq.transport().run == 1);
  seq.advance(12000);
  CHECK(seq.request({Op::Send, A, When::AtPosition, 0, Midi::cc(74, 100), 42, beat}));
  seq.tempo(60000);
  seq.advance(24001);
  CHECK(logbook.size() == 1 && logbook[0].frame == 36000 && logbook[0].id == 42);
  Tick stopped = seq.transport().position;
  seq.input(Input::Clock, {252});
  for (int i = 0; i < 20; i++) {
    seq.input(Input::Clock, {248});
    seq.advance(1000);
  }
  CHECK(!seq.transport().playing && seq.transport().position == stopped);
  seq.input(Input::Clock, {251});
  CHECK(seq.transport().playing && seq.transport().position == stopped);
  seq.input(Input::Clock, {250});
  CHECK(seq.transport().playing && seq.transport().position == 0);
  seq.input(Input::Clock, {242, 12, 1});
  CHECK(seq.transport().position == step * 140);
  seq.stop();
  seq.tempo(119123);
  for (unsigned n = 1; n < 80; n++) {
    seq.advanceStep();
    CHECK(seq.transport().position >= n * step && seq.transport().position < n * step + 120 &&
          seq.transport().paused);
  }
  fresh();
  constexpr demo::Delta list[] = {{1, 0}, {2, 48}, {0, 48}};
  constexpr demo::Transform map[] = {{0, 100, 24}, {12, 50, 24}};
  CHECK(demo::fromTrigger(seq, A, Midi::note(121, 98), 96, list, map));
  CHECK(!seq.pattern(A).loop && seq.pattern(A).length == beat);
  seq.play();
  seq.advance(48000);
  CHECK(logbook.size() == 4 && logbook[2].midi.b == 49);
  expect(2, 12000, 127, true);
}
int main() {
  jumps();
  liveJump();
  clockAndPositions();
  expression();
  handoff();
  periods();
  atlas();
  ordered();
  cursor();
  transport();
  spill();
  arrange();
  capture();
  freeClock();
  limits();
  printf("OK: %d checks. Engine %zu bytes\n", checks, sizeof(Sequencer));
}
