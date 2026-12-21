// Small, one-clock APC Live consumer. No trace buffers, services or I/O.
// Compile on Arm and run on the host. Player::showing stays false, since
// R101's built-in SHOW is a different score with its own cursor.
#include "r101/player.hpp"
#include "rehearsal.hpp"

namespace {
using namespace r106;
using Player = r101::Player<r101::Digital>;
struct Offline {};
struct Demo {
  Offline bus;
  r96::Host<Offline> host{bus};
  r101::Digital port;
  r97::Speaker<r101::Digital> sink{port};
  r101::Ingress<r101::Digital> ingress{sink};
  Player player{sink};
  Cursor cursor;
  uint32_t session = 0;
  bool block(Frame f, int16_t *out) {
    // Synchronous host model. Use the same tickets and latch as a controller.
    if (sink.stamp().epoch || player.p.m.panic || host.session(r96::Origin::Replay) != session)
      return false;
    bool ok = cursor.dispatch(f, [&](Gesture g) {
      return host.receive(session, {Byte(g.cable * 16 + (g.status >> 4)), g.status, g.a, g.b},
                          f / 48 * 1000);
    });
    if (!ok) return false;
    player.drain(host);
    player.render(out);
    return !player.p.m.drops && !player.conflicts && !player.rejected;
  }
};
Demo demo;
static_assert(sizeof(events) == 384 && sizeof(Cursor) == 4);
} // namespace

// Called once, explicitly. Feed a fresh factory Panel, never a user's set.
int runExample() {
  auto &x = demo.player;
  x.init();
  if (!x.bank || !r106::prepare(x.p)) return 1;
  demo.host.observe = [](const r96::Event &e) { return demo.ingress.observe(e); };
  demo.session = demo.host.replay();
  int16_t out[96];
  for (r106::Frame f = 0; f <= r106::stop; f += 48)
    if (!demo.block(f, out)) return 2;
  for (auto v : out)
    if (v) return 3;
  if (!demo.cursor.done() || x.p.m.seq.transport().playing || x.p.m.attacks.hits[1] != 74) return 4;
  if (x.p.m.song.clip[2][4].steps[23].key != 72) return 5;
  x.p.m.armed = 0;
  if (r106::prepare(x.p)) return 6; // refuse the now populated slot
  return 0;
}

#ifndef __arm__
int main() {
  r106::Cursor skipped;
  if (skipped.dispatch(48, [](auto) { return true; }) || skipped.index) return 7;
  if (skipped.dispatch(0, [](auto) { return false; }) || skipped.index) return 8;
  return runExample();
}
#endif
