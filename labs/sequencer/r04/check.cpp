// R04 headless contract. No device I/O, synth, or wall clock.
// These executable examples exercise calls inside assertions even in Release builds.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "project.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <tuple>
#include <vector>

using namespace mini;
using K = CueKind;
namespace {
// Collect both kinds of callback in their actual handoff order.
using Action = std::tuple<Frame, Tick, int, int, int, Id>;
struct Test {
  CueTrack track;
  std::vector<Action> log;
  Sequencer s{{this, midi, nullptr, cue}};
  Test() { s.bind(&track); }
  static void midi(void *p, const Output &o) {
    static_cast<Test *>(p)->log.emplace_back(o.frame, o.position, o.midi.status, o.midi.a, o.midi.b,
                                             o.id);
  }
  static void cue(void *p, const CueOutput &o) {
    static_cast<Test *>(p)->log.emplace_back(o.frame, o.at, int(o.kind), o.target, o.value, o.id);
  }
};

void order() {
  Test t;
  auto &s = t.s;
  auto &c = t.track;
  auto old = c.add({0, K::Parameter, 3, 0});
  assert(c.add({step, K::Parameter, 3, -3000}));
  assert(c.add({step, K::Routes, 1, 2}));
  assert(c.add({step, K::Effect, 1, 5}));
  assert(c.add({step, K::Instrument, 1, 7}));
  assert(c.add({step, K::Tempo, 0, 100000}));
  assert(c.update(old.id, {step, K::Parameter, 3, 9000}));
  // A committed release, an earlier authored note on another track, then a PC and CC.
  assert(s.add({}, {0, step, Midi::note(36)}));
  assert(s.add({1, 0}, {step, 0, Midi::note(72)}));
  assert(s.add({}, {step, 0, {192, 9}}));
  assert(s.add({}, {step, 0, Midi::cc(74, 100)}));
  s.play();
  s.advance(6000);
  assert(t.log.size() == 1 && s.transport().milliBpm == 120000);
  s.advance(1);
  assert(t.log.size() == 11 && s.transport().milliBpm == 100000);
  const int kinds[] = {0, 1, 2, 3, 4, 4, 128, 192, 176, 144};
  for (size_t i = 1; i < t.log.size(); ++i) {
    const auto &[frame, at, kind, target, value, id] = t.log[i];
    assert(frame == 6000 && at == step && kinds[i - 1] == kind);
    if (i == 5) assert(value == 9000 && id == old.id);
    if (i == 6) assert(value == -3000);
  }
  assert(s.stats().cues == 6 && s.stats().emitted == 5);
  s.reset();
  assert(!s.cues());
  s.play();
  s.advance(6001);
  assert(t.log.size() == 11);
}

void seekAndEdit() {
  Test t;
  auto &s = t.s;
  auto &c = t.track;
  const auto line = c.add({bar, K::Parameter, 1, -8000, beat, 8000, 4});
  assert(line && c.add({bar, K::Instrument, 1, 9}));
  s.play();
  assert(s.seek(bar + 1));
  s.advance(5999);
  assert(t.log.empty()); // No implicit in-progress fade or program.
  s.advance(2);
  assert(t.log.size() == 1 && std::get<4>(t.log.back()) == -4000);
  assert(s.seek(bar + beat + 1));
  s.advance(50000);
  assert(t.log.size() == 1);
  for (int i = 0; i < 2; ++i) {
    assert(s.seek(bar + 2 * step));
    s.advance(1);
    assert(t.log.size() == size_t(i + 2) && std::get<4>(t.log.back()) == 0);
  }
  // An edit to the past stays silent until a real crossing.
  assert(c.update(line.id, {bar, K::Parameter, 1, 1234}));
  s.advance(13000);
  assert(t.log.size() == 3);
  assert(c.update(line.id, {s.transport().position, K::Parameter, 1, 3141}));
  s.advance(1);
  assert(t.log.size() == 4 && std::get<4>(t.log.back()) == 3141);
  assert(s.seek(bar));
  s.pause();
  s.advance(100);
  assert(t.log.size() == 4);
  s.play();
  s.advance(1);
  assert(t.log.size() == 5 && std::get<2>(t.log.back()) == int(K::Instrument));
  assert(c.erase(line.id));
  assert(!c.erase(line.id) && c.points() == 1);
}

void liveBoundary() {
  Test t;
  auto &s = t.s;
  assert(t.track.add({step, K::Instrument, 1, 50}));
  assert(t.track.add({bar, K::Routes, 1, 1}));
  assert(s.request({Op::Send, {}, When::AtFrame, 6000, Midi::cc(74, 20)}));
  const InputEvent in[] = {{6000, Input::Monitor, Midi::cc(74, 30)},
                           {6000, Input::Monitor, Midi::cc(74, 40)}};
  s.play();
  assert(s.process(6001, in, 2));
  assert(t.log.size() == 4);
  for (int i = 0; i < 4; ++i)
    assert(std::get<4>(t.log[i]) == 20 + i * 10);
  // Mark the next downbeat during a step, then resume at the same frame.
  assert(s.request({Op::One, {}, When::AtFrame, 6002}));
  s.advanceStep();
  assert(t.log.size() == 5 && std::get<1>(t.log.back()) == bar);
  s.play();
  s.advance(1);
  assert(t.log.size() == 5);
  // A MIDI Song Position Pointer has the same inclusive landing as seek().
  assert(s.input(Input::Clock, {242, 1, 0}));
  s.advance(1);
  assert(t.log.size() == 6 && std::get<1>(t.log.back()) == step);
}

void tempoAndStop() {
  Test t;
  auto &s = t.s;
  assert(t.track.add({step / 2, K::Tempo, 0, 60000}));
  assert(t.track.add({step, K::Effect, 2, 500}));
  assert(s.add({}, {step, step, Midi::note(44)}));
  assert(s.request({Op::Stop, {}, When::AtFrame, 9000}).status == Status::Queued);
  s.advanceStep();
  assert(s.transport().frame == 9000 && s.transport().position == step && t.log.size() == 1);
  // Known Stop supersedes both the score cue and the new attack.
  s.play();
  assert(s.pending() == 1);
  s.advance(1);
  assert(t.log.size() == 1 && !s.transport().playing);
  s.play();
  s.advance(12001);
  assert(t.log.size() == 4 && std::get<2>(t.log[2]) == int(K::Effect));
  s.stop();
  s.advance(12000);
  assert(t.log.size() == 5 && std::get<2>(t.log.back()) == 128);
}

std::vector<Action> run(Frame window) {
  Test t;
  auto &s = t.s;
  auto &c = t.track;
  assert(c.span(beat, true));
  assert(c.add({0, K::Tempo, 0, 133333}));
  assert(c.add({step + 19, K::Tempo, 0, 97311}));
  assert(c.add({beat - 1, K::Effect, 1, 0}));
  assert(c.add({22, K::Routes, 1, 5}));
  assert(c.add({1, K::Parameter, 3, 10000, 2 * step + 1, -10000, 17}));
  assert(s.add({}, {step + 19, step, Midi::note(65)}));
  s.play();
  while (s.transport().frame < 112000)
    s.advance(std::min(window, 112000 - s.transport().frame));
  assert(std::get<1>(t.log[1]) == 1 && std::get<1>(t.log[2]) == 22);
  assert(std::get<0>(t.log[1]) == 1 && std::get<0>(t.log[2]) == 1);
  assert(std::get<4>(t.log[3]) == 10000 - 20000 / 17);
  assert(s.stats().cues > 84 && !s.stats().overflow);
  return t.log;
}

void bounds() {
  CueTrack c;
  assert(!c.span(1, false));
  assert(!c.add({-1, K::Effect, 1, 2}));
  assert(!c.add({0, K::Tempo, 1, 120000}));
  assert(!c.add({0, K::Tempo, 0, 300001}));
  assert(!c.add({0, K::Routes, -1, 1}));
  assert(!c.add({0, K::Instrument, 1, 65536}));
  assert(!c.add({0, K::Effect, 1, 2, 1, 5, 1}));
  assert(!c.add({0, K::Parameter, 1, -10001}));
  assert(!c.add({0, K::Parameter, 1, 0, 2, 10000, 3}));
  assert(!c.add({1, K::Parameter, 1, 0, maxLength - 1, 10000, 1}));
  auto a = c.add({0, K::Parameter, 1, -10000, maxLength - 1, 10000, 510});
  assert(a && !c.span(bar, true));
  assert(c.add({0, K::Effect, 65535, 65535}));
  assert(c.update(a.id, {1, K::Parameter, 1, 0, beat, 0, 511}).status == Status::Full);
  assert(c.add({0, K::Effect, 1, 1}).status == Status::Full);
  assert(c.rows() == 2 && c.points() == CueTrack::maxPoints);
  CueRow row;
  assert(c.row(0, row) && row.cue.value == -10000);
  assert(c.erase(a.id) && c.points() == 1);
  for (int i = 1; i < CueTrack::maxCues; ++i)
    assert(c.add({i, K::Routes, 1, i}));
  assert(c.add({0, K::Instrument, 1, 1}).status == Status::Full);
}

std::vector<uint8_t> data;
size_t cursor;
bool writeRecord(const void *src, unsigned n) {
  assert(n <= 29);
  auto p = static_cast<const uint8_t *>(src);
  data.insert(data.end(), p, p + n);
  return true;
}
bool readRecord(void *dst, unsigned n) {
  if (cursor + n > data.size()) return false;
  std::copy_n(data.data() + cursor, n, static_cast<uint8_t *>(dst));
  cursor += n;
  return true;
}
void stream() {
  Test a, b;
  assert(a.track.span(maxLength, true));
  assert(a.track.add({1, K::Effect, 1, 1}));
  assert(a.track.add({0, K::Parameter, 1, -10000, bar, 10000, 384}));
  assert(a.track.erase(1));
  for (int i = 1; i < CueTrack::maxCues; ++i)
    assert(a.track.add({0, K::Instrument, 65535, 65535}));
  assert(a.track.points() == CueTrack::maxPoints);
  for (int i = 0; i < maxRows; ++i)
    assert(a.s.add({}, {i, 0, Midi::cc(74, i % 128)}));
  assert(score::save(a.s, writeRecord) && data.size() <= score::maxBytes);
  assert(score::load(b.s, b.track, readRecord) && cursor == data.size());
  auto saved = data;
  data.clear();
  assert(score::save(b.s, writeRecord) && data == saved);
  a.s.play();
  b.s.play();
  a.s.advance(96001);
  b.s.advance(96001);
  assert(a.log == b.log && a.s.stats().cues == 512);
  b.s.stop();
  data.pop_back();
  cursor = 0;
  assert(!score::load(b.s, b.track, readRecord));
  data = saved;
  data[score::headerBytes + 8] = 255; // Unknown kind.
  cursor = 0;
  assert(!score::load(b.s, b.track, readRecord));
  data = saved;
  std::copy_n(data.data() + score::headerBytes, 4, data.data() + score::headerBytes + score::cueBytes);
  cursor = 0;
  assert(!score::load(b.s, b.track, readRecord)); // Duplicate ID.
}
} // namespace
int main() {
  order();
  seekAndEdit();
  liveBoundary();
  tempoAndStop();
  bounds();
  stream();
  const auto reference = run(1);
  for (Frame n : {17, 47, 48, 64, 127, 512, 4096, 112000})
    assert(run(n) == reference);
  std::printf("R04 PASS. %zu callbacks match across 9 window sizes. CueTrack %zu B, SQC1 <= %u B.\n",
              reference.size(), sizeof(CueTrack), score::maxBytes);
}
