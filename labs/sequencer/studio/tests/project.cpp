#include "project.hpp"
#include "editor.hpp"
#include "train.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace mini;
namespace {
constexpr unsigned limit = studio::score_io::maxBytes;
static_assert(limit == 6413);
uint8_t image[limit], copy[limit];
unsigned cursor, available, largest;
bool put(const void *src, unsigned n) {
  largest = std::max(largest, n);
  if (n > available - cursor) return false;
  std::memcpy(image + cursor, src, n);
  cursor += n;
  return true;
}
bool get(void *dest, unsigned n) {
  largest = std::max(largest, n);
  if (n > available - cursor) return false;
  std::memcpy(dest, image + cursor, n);
  cursor += n;
  return true;
}
unsigned save(const Sequencer &s) {
  available = limit;
  cursor = 0;
  assert(studio::saveScore(s, put));
  return cursor;
}
bool load(Sequencer &s, unsigned n) {
  available = n;
  cursor = 0;
  return studio::loadScore(s, get);
}
void roundTrip(Sequencer &s, Sequencer &out) {
  unsigned n = save(s);
  std::memcpy(copy, image, n);
  assert(load(out, n) && cursor == n);
  assert(!out.transport().playing && !out.transport().paused && !out.transport().frame &&
         out.transport().recorder == -1 && !out.voices() && !out.scheduled() && !out.pending());
  assert(save(out) == n && !std::memcmp(copy, image, n));
  for (int i = 0; i < s.rows(); ++i) {
    Row a, b;
    assert(s.row(i, a) && out.row(i, b));
    assert(a.id == b.id && a.pass == b.pass && a.event.at == b.event.at);
  }
}
unsigned messages;
void receive(void *, const Output &) {
  ++messages;
}

void takeover() {
  Sequencer s;
  studio::Train train;
  train.start(s);
  train.tick(s, 2200);
  assert(s.pending() == 8);
  train.lead(s);
  assert(!train.automatic() && s.pending() == 0);
  assert(s.request({Op::Scene, {0, 1}, When::NextBar}));
  train.tick(s, 2500);
  assert(s.head(1).slot == 1 && s.head(1).enabled && s.transport().frame == 4700 * 48u);
  train.start(s);
  assert(s.tempo(300000));
  train.tick(s, 7201);
  assert(train.section() == 9 && !s.head(0).enabled);
  train.tick(s, 810);
  assert(train.section() == 10 && s.head(0).enabled && !s.stats().overflow && !s.stats().rejected);
  train.lead(s);
  s.stop();
  const auto first = s.transport().frame;
  train.tick(s, 50);
  assert(!s.transport().playing && s.transport().frame == first + 2400);

  s.reset();
  Mix m;
  m.echoes = 2;
  assert(s.mix(0, m) && s.add({0, 0}, {0, step, Midi::note(60)}));
  assert(s.add({0, 0}, {step, step, Midi::note(61)}));
  s.play();
  train.tick(s, 1);
  s.stop();
  assert(s.scheduled() && s.stats().emitted == 1);
  train.tick(s, 1000);
  assert(!s.transport().playing && !s.voices() && !s.scheduled());
  assert(s.stats().emitted == 6); // original note + two echoes, no second step

  // Studio can preload song 1 before turning on the conductor.
  demo::load(s, 1);
  assert(s.tempo(121000));
  auto extra = s.add({0, 0}, {step, step / 2, Midi::note(36)});
  assert(extra);
  train.resume(s);
  assert(train.automatic() && train.section() == 0 && s.transport().playing);
  assert(s.transport().milliBpm == 121000 && s.rows() == 126 && !s.head(1).enabled);
  train.tick(s, 4000);
  assert(train.section() == 2 && s.head(1).enabled && s.erase(extra.id));
}

// Host-side trace only. Absolute time restarts on recall, musical timing must match.
struct Trace {
  Frame origin;
  std::vector<std::array<uint64_t, 9>> events;
  static void append(void *context, const Output &o) {
    auto &t = *static_cast<Trace *>(context);
    t.events.push_back({o.frame - t.origin, uint64_t(o.position), o.track, unsigned(o.port),
                        o.midi.status, o.midi.a, o.midi.b, o.midi.source, o.id});
  }
};

void playback() {
  Sequencer s, restored;
  s.reset(74);
  s.play();
  assert(s.overdub(1));
  assert(s.input(Input::Record, Midi::cc(71, 102, 3, 1)));
  assert(s.input(Input::Record, Midi::note(68, 87, 3, 1)));
  s.advance(721);
  assert(s.input(Input::Record, Midi::note(68, 0, 3, 1)));
  s.stop();
  auto p = s.pattern({0, 0});
  p.curve = {74, 3, true, true, {}};
  for (int i = 0; i < 16; ++i)
    p.curve.values[i] = i * 7;
  assert(s.pattern({0, 0}, p));
  auto gap = s.add({0, 0}, {step, step, Midi::note(60)});
  assert(gap && s.erase(gap.id));
  assert(s.add({0, 0}, {step * 3, step, Midi::note(64), 57, 3, 1}));
  Mix m;
  m.swing = 35;
  m.echoes = 2;
  assert(s.mix(0, m));
  roundTrip(s, restored);

  Trace before{s.transport().frame, {}}, after{0, {}};
  s.attach({&before, Trace::append});
  restored.attach({&after, Trace::append});
  s.play();
  restored.play();
  s.advance(10 * hz);
  for (int i = 0; i < 10000; ++i)
    restored.advance(48);
  assert(!s.stats().overflow && !restored.stats().overflow);
  assert(before.events.size() > 5 * 64 && before.events == after.events);
  std::printf("Recall preserved all %zu timed events over five bars, stopped echoes drained\n",
              before.events.size());
}

void edited() {
  Sequencer s, out({nullptr, receive});
  for (int song = 0; song < 6; ++song) {
    demo::load(s, song);
    roundTrip(s, out);
    assert(!s.stats().overflow);
  }
  demo::load(s, 1);
  assert(save(s) == 3502);
  assert(s.tempo(119123));
  assert(s.arp({step / 2, 135, 3, Order::Bounce, true}));
  auto m = s.mix(7);
  m.transpose = -13;
  m.velocity = 152;
  m.swing = 42;
  m.speed = -1;
  m.direction = Direction::Pendulum;
  m.echoes = 3;
  m.delay = beat + 17;
  assert(s.mix(7, m));
  m.mute = true;
  assert(s.mix(2, m));
  auto p = s.pattern({5, 2});
  p.length = step * 7;
  p.loop = false;
  p.freeFrames = 42000;
  p.curve = {71, 4, true, false, {}};
  for (unsigned i = 0; i < 16; ++i)
    p.curve.values[i] = i * 7;
  assert(s.pattern({5, 2}, p));
  assert(s.scene(1, {{2, 1, 0, keep, halt, 1, 1, 2}}));
  auto id = s.add({3, 2}, {step * 10 + 12, step + 999, Midi::note(76, 80, 7, 3), 67, 3, 5});
  assert(id);
  assert(s.request({Op::StopTrack, {7, 0}}));
  assert(s.request({Op::Launch, {6, 2}}));
  constexpr int list[] = {0, 1, 2, 1};
  assert(s.chain(0, list, 4));
  s.play();
  assert(s.overdub(5));
  assert(s.input(Input::Record, Midi::note(62, 107, 9, 2)));
  s.advance(721);
  assert(s.input(Input::Record, Midi::note(62, 0, 9, 2)));
  s.advance(100000);
  assert(s.input(Input::Record, Midi::cc(74, 49, 5, 3)));
  assert(s.input(Input::Record, Midi::note(65, 111, 5, 3))); // no release, on purpose
  s.endTake();
  Pass a, b;
  assert(s.passes() == 2 && s.pass(0, a) && s.pass(1, b) && a.group == b.group);
  assert(s.mutePass(a.id, true));
  assert(s.request({Op::Scene, {0, 2}, When::NextBar}));
  assert(s.head(0).index == 1);
  roundTrip(s, out);
  assert(!messages && out.head(0).count == 4 && out.head(0).index == 1 && out.head(0).slot == 1);
  assert(!out.head(7).enabled && out.head(6).slot == 2 && out.transport().milliBpm == 119123);
  assert(out.pattern({5, 2}).curve.values[15] == 105 && out.pattern({5, 2}).freeFrames == 42000);
  assert(out.mix(7).transpose == -13 && out.mix(2).mute && out.arp().latch);
  // A copied take has a new group. Undoing the copy must leave the original intact.
  assert(s.copy({5, 0}, {5, 1}));
  roundTrip(s, out);
  assert(out.passes() == 4 && out.undo({5, 1}) && out.passes() == 2);
  roundTrip(out, s);
  assert(out.pass(0, a) && a.muted && out.mutePass(a.id, false));
  const int count = out.rows();
  assert(out.undo({5, 0}) && !out.passes() && out.rows() == count - 4);
  assert(out.erase(id.id) && out.rows() == count - 5);
  assert(out.add({5, 2}, {0, step, Midi::note(63)}).id > b.id);
  out.play();
  out.advance(48000);
  assert(messages && !out.stats().overflow);
  std::puts("Edited score round-trip, disabled slots, chains, free timing, curves, mixer, arp, take "
            "undo, IDs and sink passed");
}

void bounds() {
  Sequencer full, out;
  assert(save(full) == studio::score_io::fixedBytes);
  assert(!studio::saveScore(full, nullptr) && !studio::loadScore(out, nullptr));
  assert(full.beginFree({0, 0}) && !studio::saveScore(full, put));
  full.reset(999);
  full.play();
  for (int i = 0; i < maxPasses; ++i) {
    assert(full.overdub(1));
    assert(full.input(Input::Record, Midi::note(60 + i)));
    full.endTake();
  }
  full.stop();
  while (full.rows() < maxRows)
    assert(full.add({2, 1}, {full.rows() * step, step, Midi::note(64)}));
  roundTrip(full, out);
  assert(cursor == limit && largest == 29 && out.rows() == maxRows && out.passes() == maxPasses);
  assert(out.undo({1, 0}) && out.rows() == maxRows - 1);
  for (unsigned n : {0u, 1u, 28u, 29u, 100u, 750u, 876u, 877u, 900u, 1025u, limit - 1}) {
    cursor = 0;
    available = n;
    assert(!studio::saveScore(full, put) && cursor <= n);
    assert(!load(out, n) && !out.rows() && !out.passes() && !out.transport().playing);
  }
  assert(save(full) == limit);
  for (unsigned index : {0u, 4u, 5u, 7u, 8u, 28u, 29u, 53u, 229u + 8u, 229u + 11u, 877u + 8u, 877u + 9u,
                         1037u + 12u, 1037u + 13u, 1037u + 14u, 1037u + 16u, 1037u + 18u}) {
    const auto old = image[index];
    image[index] = 255;
    assert(!load(out, limit) && !out.rows());
    image[index] = old;
  }
  assert(load(out, limit));
  std::printf(
      "SQP1 full pool %u bytes, largest transfer %u, truncated streams and invalid records rejected\n",
      limit, largest);
}
} // namespace
int main() {
  takeover();
  playback();
  edited();
  bounds();
}
