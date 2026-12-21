// No devices or sound. Check both the transport boundary and the standalone tap.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "mini/cues.hpp"
#include "mini/retrospective.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
using namespace mini;
namespace {
PlayedBar edge(unsigned n) {
  return {96000ULL * n, bar * n, n, 120000};
}
Gesture note(Frame frame, int velocity, int source = 0, int channel = 0) {
  return Gesture::midi(
      {frame, Tick(frame * 120), Midi::note(50, velocity, channel, source), Port::Playback, 0, 42});
}
struct State {
  HeldKeys<4> keys;
  int rack = 7;
};
void carry() {
  State live, start;
  Retrospective<State, 4> history;
  Take<4> take;
  history.begin(edge(0), live);
  auto enter = [&](Gesture g) {
    assert(history.push(g));
    live.keys.observe(g);
  };
  enter(note(1, 70, 1));
  enter(note(1, 80, 2));
  enter(note(1, 90, 1, 1));
  enter(note(2, 101, 1));
  assert(history.recover(take, start).status == Recovery::TooShort);
  for (unsigned n = 1; n <= 19; n++)
    history.boundary(edge(n), live);
  enter(note(edge(19).frame, 0, 1));
  auto zero = note(edge(19).frame, 0, 2);
  zero.message.status = 144; // retain the original form of note-off
  enter(zero);
  enter(note(edge(19).frame + 3, 0, 1, 1));
  live.rack = 11;
  for (unsigned n = 20; n <= 27; n++)
    history.boundary(edge(n), live);
  enter(note(edge(27).frame, 0, 1)); // belongs to the unfinished bar
  assert(history.overwritten() == 4 && live.keys.count == 0);
  auto w = history.recover(take, start);
  assert(w.status == Recovery::Ready && w.begin.index == 19 && w.end.index == 27);
  assert(take.length() == 768000 && take.size() == 3 && start.keys.count == 4 && start.rack == 7);
  assert(take.row(0)->event.frame == 0 && take.row(1)->event.message.status == 144);
  take.visit(0, take.length(), [&](const TakeRow &r) { start.keys.observe(r.event); });
  assert(start.keys.count == 1 && start.keys.keys[0].midi.b == 101);
  // Current-bar pressure evicts exactly one required event. Never clobber a good take.
  enter(note(edge(27).frame + 1, 60));
  w = history.recover(take, start);
  assert(w.status == Recovery::Overwritten && w.lost == 1 && w.rows == 3);
  assert(start.keys.count == 1 && take.size() == 3);
  history.boundary(edge(28), live);
  assert(history.recover(take, start).status == Recovery::Ready && take.size() == 2);
  assert(start.keys.count == 1 && start.rack == 11);
  // Recovery, stable ties, insertion at the front and editing a full take.
  assert(take.row(0)->id == 1 && take.row(1)->id == 2);
  assert(take.add(note(0, 100)).id == 3 && take.add(note(17, 88)).id == 4);
  assert(take.update(4, note(3, 92)) && take.update(1, note(3, 76)));
  assert(take.row(1)->id == 1 && take.row(2)->id == 4);
  assert(take.update(4, note(0, 91)) && take.row(0)->id == 3 && take.row(1)->id == 4);
  assert(!take.update(5, note(0, 0)) && take.size() == 4);
}
void missing() {
  Retrospective<int, 3> h;
  int saved = 3;
  Take<1> t;
  h.begin(edge(0), 1);
  for (unsigned n = 1; n <= 6; n++)
    h.boundary(edge(n), 1);
  h.boundary(edge(8), 2); // missed a boundary
  assert(h.inspect().status == Recovery::Missing);
  for (unsigned n = 9; n <= 16; n++)
    h.boundary(edge(n), 9);
  assert(h.recover(t, saved).status == Recovery::Ready && saved == 2 && t.size() == 0);
  h.gap(); // an upstream overrun with an unknown count
  assert(!h.push(note(1, 100)));
  assert(h.recover(t, saved).status == Recovery::Missing);
  h.begin(edge(0), 4, false); // incomplete starting projection
  for (unsigned n = 1; n <= 8; n++)
    h.boundary(edge(n), 9);
  assert(h.inspect().status == Recovery::Missing);
  h.begin(edge(0), 3);
  assert(h.push(note(1, 100)) && h.push(note(1, 110)));
  for (unsigned n = 1; n <= 8; n++)
    h.boundary(edge(n), 4);
  assert(h.recover(t, saved).status == Recovery::Full && t.size() == 0 && saved == 2);
  assert(!h.push(note(123, 1)) && h.inspect().status == Recovery::Missing);
  HeldKeys<1> one;
  one.observe(note(0, 40));
  one.observe(note(1, 70));
  assert(!one.complete && one.count == 1);
}
void editing() {
  Take<5> t;
  t.reset(100);
  auto a = t.add(note(60, 77));
  auto b = t.add(Gesture::cue({60, 7200, 44, CueKind::Effect, 1, 21}, 7));
  auto c = t.add(note(60, 0));
  assert(a && b && c && t.row(1)->event.message.source == 7);
  assert(!t.update(a.id, note(100, 77)) && !t.erase(400));
  assert(t.update(a.id, note(70, 80)) && t.row(2)->id == a.id);
  assert(t.update(a.id, note(60, 90)) && t.row(0)->id == a.id);
  assert(t.erase(c.id) && !t.row(2));
  assert(!t.add(note(0, 0), b.id));
  assert(t.add(note(99, 0)).id > c.id);
  std::vector<Id> order;
  auto send = [&](const TakeRow &r) { order.push_back(r.id); };
  t.visit(0, 60, send);
  assert(order.empty());
  t.visit(60, 61, send);
  t.visit(61, 100, send);
  assert((order == std::vector<Id>{a.id, b.id, 4}));
}
void clock() {
  // Very long silent spans and irregular windows yield the same marks.
  for (Frame block : {47, 64, 1050000}) {
    std::vector<PlayedBar> edges;
    Sequencer s({&edges, nullptr, nullptr, nullptr, [](void *p, const PlayedBar &b) {
                   static_cast<std::vector<PlayedBar> *>(p)->push_back(b);
                 }});
    CueTrack cues;
    assert(cues.add({bar, CueKind::Tempo, 0, 103123}));
    s.bind(&cues);
    s.play();
    Frame remaining = 1050000;
    while (remaining) {
      auto n = std::min(block, remaining);
      s.advance(n);
      remaining -= n;
    }
    assert(edges.size() == 9 && edges.front().frame == 96000);
    for (size_t i = 1; i < edges.size(); ++i) {
      assert(edges[i].frame == 96000 + (i * bar * 1000 + 103122) / 103123);
      assert(edges[i].milliBpm == 103123 && edges[i].index == i + 1);
    }
    s.reset();
    edges.clear();
    s.play();
    s.advance(48000);
    assert(s.seek(8 * bar));
    s.advance(48000);
    assert(edges.size() == 1 && edges.back().frame == 96000 &&
           edges.back().position == 8 * bar + 2 * beat);
    assert(s.seek(0));
    s.pause();
    s.advance(98000);
    s.play();
    s.advance(96000);
    assert(edges.size() == 2 && edges.back().frame == 290000 && edges.back().position == bar);
  }
}
} // namespace
int main() {
  carry();
  missing();
  editing();
  clock();
  std::puts("R24 boundaries, tempo, overlap, carry, editing, overwrite and missing history passed");
}
