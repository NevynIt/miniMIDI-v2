#include "transport.hpp"
#include <cassert>
using namespace rehearsal;
static test::Rig r;
static void pad(int note) {
  r.tap(98);
  assert(r.p.page == live::Home);
  r.tap(note);
  assert(r.p.page == live::Scenes);
}
static void reset() {
  r.~Rig();
  new (&r) test::Rig();
}
int main() {
  for (bool second : {false, true}) {
    reset();
    r.choose(second);
    r.play(second ? test::Show : test::Stock);
    while (r.frame < r107::stop)
      r.render();
    assert(r.hash == (second ? 0xb0e59c9du : 0x306f6dbcu));
    r.render();
    assert(!r.player.motion.active && !r.m.drops);
  }
  reset();
  r.choose(true);
  auto &travel = r.player.motion;
  auto &motion = travel.k.motion;
  auto &s = r.m.song.strip[2];
  pad(2);
  assert(travel.pending == panel && motion.revision() == 1);
  r.render(); // while stopped nothing is submitted, arm stays pending
  assert(!motion.owner() && !motion.enabled());
  r.play(test::Free);
  unsigned i = 0;
  for (unsigned f = 0; f <= 4 * loop; f += 48) {
    if (f == 144000) r.tap(85);
    while (i < turnCount && turns[i].frame == f) {
      auto e = turns[i++];
      r.send(1, 176, 47 + e.knob, e.delta & 127);
    }
    if (f == 2 * loop) pad(4);
    if (f == 3 * loop) pad(3);
    if (f == handFrame) r.send(1, 176, 48, 1);
    if (f == 4 * loop - 48) pad(2);
    r.render();
    if (f == loop)
      assert(motion.revision() == 2 && !motion.owner() && r.m.seq.head(2).slot == 3 &&
             !std::memcmp(&motion.saved(), &learned, sizeof learned));
    if (f == 2 * loop) assert(motion.reversed() && s.x == 19);
    if (f == handFrame) assert(!motion.reversed() && s.tone == 44 && s.x == 57 && motion.enabled() == 2);
  }
  assert(motion.writing(panel));
  r.send(1, 176, 53, 4);
  auto keep = s.x;
  r.player.retire(r96::Origin::Replay, panel);
  assert(!motion.owner() && s.x == keep && motion.revision() == 2);
  pad(5);
  r.render();
  assert(!motion.enabled() && !travel.active && s.x == keep && s.tone == 44);
  pad(3);
  assert(motion.enabled() == 3);
  r.shift(81);
  r.render();
  assert(!motion.enabled() && !travel.active && r.m.panic);
  for (auto x : r.pcm)
    assert(!x);
  std::printf("Optional Home integration %zu B. R107 Stock and Afterglow SHOW hashes unchanged. Learn, "
              "forward, reverse, K1 takeover, panel loss, motion off and Panic passed.\n",
              sizeof(Travel));
}
