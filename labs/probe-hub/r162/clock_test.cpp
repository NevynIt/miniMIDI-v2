#include "clock.hpp"
#include <cassert>
#include <cstdio>
using namespace hat;

static mini::Sequencer song;
static State s;
bool dispatch(void *, Action a) {
  assert(a.frame == song.transport().frame);
  if (a.kind == Transport) {
    if (a.a)
      song.play();
    else
      song.stop();
  } else if (a.kind == EditBegin) {
    assert(a.a == 2 && !a.b && a.c == 3);
  } else if (a.kind == EditEnd) {
    assert(a.a == 2 && !a.b && a.c == 3);
    assert(song.add({a.a, a.b},
                    {mini::step * a.c, mini::step / 2, mini::Midi::note(67)}));
  } else
    return false;
  return true;
}
int main() {
  Surface ui(48000, dispatch, nullptr);
  assert(song.pattern({2, 0}, {mini::bar * 2}));
  auto sample = [&](Byte keys, unsigned elapsed) {
    song.advance(elapsed);
    assert(follow(s, song, 2));
    assert(ui.sample(song.transport().frame, keys, s));
  };
  auto button = [&](Byte k) {
    sample(k, 0);
    sample(k, 480);
  };
  auto tap = [&](Byte k) {
    button(k);
    button(0);
  };
  auto check = [&](unsigned step) {
    assert(follow(s, song, 2));
    auto h = mm160::position(song, 2);
    auto v = ui.screen(s);
    assert(v.channel == 0 && v.state.lane == 2 && v.cursor == step);
    assert(v.first == h.window(v.view == Steps ? 4 : 32, 0));
    std::printf("R160 frame=%llu step=%d first=%d held=%d\n",
                (unsigned long long)h.frame, step + 1, v.first + 1, v.held);
  };
  button(0);
  tap(Down);
  tap(Down);
  tap(Right);
  assert(ui.screen(s).cursor == 1);
  button(K2);
  auto play = [&](unsigned frames) { song.advance(frames); };
  button(0);
  play(23999 - 960);
  button(Center);
  check(3);
  play(1);
  check(4);
  play(23999);
  check(7);
  play(1);
  check(8);
  play(143999);
  check(31);
  play(1);
  check(0);
  assert(song.seek(mini::step * 23));
  check(23);
  assert(song.seek(mini::step * 2));
  check(2);
  button(0);
  assert(hits(s, song) == (1u << 3));
  tap(Down);
  for (unsigned i = 0; i < 32; i++) {
    assert(song.seek(mini::step * i));
    assert(follow(s, song, 2));
    auto v = ui.screen(s);
    assert(v.view == Overview && v.first == 0 && v.cursor == i);
  }
  tap(K2);
  assert(!s.running && ui.screen(s).cursor == 1);
  tap(Left);
  assert(ui.screen(s).cursor == 0);
  assert(song.pattern({2, 0}, {mini::bar * 3}));
  assert(!follow(s, song, 2) && !s.steps);
  puts("R160 follow, paired edit on step 4, overview, stopped browse and "
       "length refusal passed");
}
