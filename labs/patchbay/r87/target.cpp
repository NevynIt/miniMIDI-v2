// Link probe in a private copy of Studio. Select once before either host or
// Studio starts. All endpoints are injected by the caller. No I/O drivers.
#include "stock.hpp"
#include <new>
using namespace stock;
union Modes {
  patchbay::Engine classic;
  Rig headless;
  Modes() : classic() {}
};
Modes modes;
Hub inventory;
patchbay::Engine &studioGraph() { return modes.classic; }

// Force the whole application path into the target map. The host smoke test
// calls the same entry points with descriptors and a digital consumer.
extern "C" Rig *stockBoot(const Setup &setup, Deliver write, void *ctx) {
  return new (&modes.headless) Rig(inventory, setup, write, ctx);
}
extern "C" bool stockPlug(unsigned role, unsigned path, Byte address,
                          uint16_t vid, uint16_t pid, bridge::Bytes bytes,
                          unsigned clock) {
  uint32_t epoch;
  if (inventory.attach(path, address, vid, pid, bytes, clock, epoch) !=
      bridge::inventory::Result::Ok)
    return false;
  if (modes.headless.attach(role, epoch))
    return true;
  inventory.detach(epoch);
  return false;
}
extern "C" bool stockBlock(unsigned width, unsigned s, uint32_t lease,
                           const Packet *packets, unsigned n, bool mute,
                           int unplug, int panicChange, int32_t *buffer) {
  auto &r = modes.headless;
  if (unplug >= 0 && !r.detach(unplug))
    return false;
  if (panicChange > 0)
    r.panic();
  if (panicChange < 0)
    r.resume();
  r.mute(mute);
  if (!r.begin(width))
    return false;
  bool ok = true;
  for (unsigned i = 0; i < n; ++i)
    ok &= r.receive(s, lease, packets[i], 0);
  if (!r.finish())
    return false;
  std::copy_n(r.pcm(), width, buffer);
  return ok;
}

#ifdef R87_SIM
#include "r79/fixtures.hpp"
#include <cassert>
#include <cstdio>
void exerciseStock() {
  unsigned n = 0;
  auto *r = stockBoot(
      {},
      [](void *ctx, unsigned d, unsigned src, const Event &e, Why) {
        assert(src == 0 && (e.status & 15) == 15 && (d == Local || d == Stage));
        ++*static_cast<unsigned *>(ctx);
      },
      &n);
  auto plug = [](unsigned role, unsigned index) {
    auto f = replay::fixtures[index];
    assert(
        stockPlug(role, role + 1, role + 1, f.vid, f.pid, f.config, f.clock));
  };
  plug(Stage, 1);
  plug(A, 4);
  int32_t digital[64];
  Packet hit{9, 159, 60, 101};
  assert(stockBlock(64, 0, r->input[0].lease, &hit, 1, false, -1, 0, digital));
  assert(n == 2 && r->keys.held == 1 && digital[63] > 0);
  assert(stockBlock(64, 0, 0, nullptr, 0, false, A, 0, digital));
  assert(n == 3 && !r->keys.active() && digital[0] == 0);
  assert(stockBlock(64, 0, 0, nullptr, 0, false, -1, 1, digital));
  assert(stockBlock(64, 0, 0, nullptr, 0, false, -1, 0, digital) &&
         r->graph.muted());
  assert(stockBlock(64, 0, 0, nullptr, 0, false, -1, -1, digital) &&
         !r->graph.muted());
  assert(r->detach(Stage));
  new (&modes.classic) patchbay::Engine();
  std::puts("R87 shared storage passed");
}
#endif
