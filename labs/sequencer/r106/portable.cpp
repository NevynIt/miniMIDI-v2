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
#include <chrono>
#include <cstdio>
#include <new>

// Host wall time only. A 48-frame deadline on Alpha still needs a board test.
// Sample whole blocks including ingress, dispatch and R97 fold, excluding setup.
int profile() {
  using namespace std::chrono;
  static long long blocks[stop / 48 + 1][5];
  long long worst = 0, highestMedian = 0;
  unsigned over = 0, peakFrame = 0;
  int16_t out[96], mono[48];
  for (int pass = 0; pass < 5; ++pass) {
    demo.~Demo();
    new (&demo) Demo{};
    demo.player.init();
    if (!prepare(demo.player.p)) return 9;
    demo.host.observe = [](const r96::Event &e) { return demo.ingress.observe(e); };
    demo.session = demo.host.replay();
    for (Frame f = 0; f <= stop; f += 48) {
      auto start = steady_clock::now();
      if (!demo.block(f, out)) return 10;
      auto fold = r97::fold48(out, mono, 32767);
      long long ns = duration_cast<nanoseconds>(steady_clock::now() - start).count();
      if (fold.limited || fold.peak > 14257) return 11;
      blocks[f / 48][pass] = ns;
      worst = std::max(worst, ns);
      over += ns > 1000000;
    }
  }
  for (Frame f = 0; f <= stop; f += 48) {
    auto &cost = blocks[f / 48];
    std::sort(cost, cost + 5);
    if (cost[2] > highestMedian) {
      highestMedian = cost[2];
      peakFrame = f;
    }
  }
  std::printf("Host only: 80005 blocks, max %lld ns, %u over 1 ms, highest per-block median %lld ns at "
              "frame %u\n",
              worst, over, highestMedian, peakFrame);
  return 0;
}

int main() {
  r106::Cursor skipped;
  if (skipped.dispatch(48, [](auto) { return true; }) || skipped.index) return 7;
  if (skipped.dispatch(0, [](auto) { return false; }) || skipped.index) return 8;
  if (int result = runExample()) return result;
  return profile();
}
#endif
