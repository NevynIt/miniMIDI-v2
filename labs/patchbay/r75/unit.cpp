#include "bridge.hpp"
#include <cassert>
using namespace unison;

int main() {
  Engine engine;
  Bridge link(engine);
  const auto ok = [](Error status) { assert(status == Error::ok); };
  auto open = [&](unsigned slot, Edit edit = Edit::None) {
    ok(link.edit(edit));
    ok(link.begin(slot, nullptr));
  };
  auto stamp = [&](uint8_t source, unsigned serial, uint8_t status, uint8_t key,
                   uint8_t vel) {
    const auto &p = link.owners().ports[source];
    return r48::Packet{p.generation, serial, source, p.path, status, key, vel};
  };
  auto send = [&](r48::Packet packet) { ok(link.send(Input::Send, packet)); };
  auto render = [&] { ok(link.render()); };
  open(0);
  // One source, two channels, another unison and an independent pedal.
  send(stamp(0, 1, 176, 64, 127));
  send(stamp(0, 2, 144, 60, 99));
  send(stamp(1, 1, 144, 60, 99));
  send(stamp(0, 3, 145, 60, 99));
  render();
  assert(link.gates() == 3 && link.attacks == 3);
  open(1, Edit::Move);
  send(stamp(0, 4, 129, 60, 0));
  send(stamp(0, 5, 128, 60, 0));
  send(stamp(1, 2, 144, 60, 0));
  render();
  assert(link.releases == 2 && link.gates() == 1 && link.gates(true) == 0);
  open(2);
  send(stamp(0, 6, 176, 64, 0));
  render();
  assert(!link.gates());

  // A stale release from before a round trip must not cut a new strike.
  open(3, Edit::Back);
  send(stamp(0, 7, 144, 60, 99));
  auto stale = stamp(0, 100, 128, 60, 0);
  render();
  open(4, Edit::Move);
  render();
  open(5, Edit::Back);
  ok(link.send(Input::Arrival, stale));
  send(stamp(0, 8, 144, 60, 100));
  render();
  assert(link.outcome(0).result == r48::Stale &&
         link.outcome(1).result == r48::Attack);
  assert(link.owners().ports[0].last == 8);
  open(6, Edit::Boost);
  ok(link.send(Input::Queue, stamp(1, 3, 144, 62, 90), 9));
  render();
  assert(link.gates() == 1);
  // Panic for one slot. Neither the old send nor a send during mute can sound.
  open(7, Edit::Panic);
  auto paused = stamp(1, 4, 144, 62, 90);
  send(paused);
  render();
  assert(link.outcome(0).result == r48::Muted);
  open(8, Edit::Resume);
  ok(link.send(Input::Arrival, paused));
  render();
  assert(link.outcome(0).result == r48::Stale);
  open(9);
  render();
  assert(!link.count() && !link.gates());
  for (unsigned i = 0; i < Frames; ++i)
    assert(!engine.block(link.mainOut()).pcm[i]);
  open(10);
  for (unsigned i = 0; i < MaxPackets; ++i)
    send(stamp(0, 9 + i, 144, 60 + i, 90));
  assert(link.send(Input::Send, stamp(1, 5, 144, 60, 90)) == Error::capacity);
  render();
  open(11);
  send(stamp(1, 5, 144, 60, 90));
  render();
  assert(link.outcome(0).result == r48::Full && link.gates() == 1);
  open(12, Edit::Detach);
  send(stamp(1, 6, 144, 60, 90));
  render();
  assert(link.gates() == 2);

  // The positive control for "overtaken". Preserve PC 2 order by waiting
  // until its delayed off has arrived, then accept the later pedal in the
  // same slot. PC 1 remains independent while the release is pending.
  open(13, Edit::Attach);
  ok(link.send(Input::Queue, stamp(1, 7, 128, 60, 19), 26));
  render();
  for (unsigned slot = 14; slot < 26; ++slot) {
    open(slot);
    if (slot == 18)
      send(stamp(0, 1, 144, 60, 96));
    render();
    assert(link.gates() == (slot < 18 ? 2 : 3));
  }
  open(26);
  send(stamp(1, 8, 176, 64, 0));
  render();
  assert(link.count() == 2 && link.outcome(0).result == r48::Release);
  assert(link.outcome(1).result == r48::Pedal && link.gates() == 1);
  open(27);
  send(stamp(0, 2, 144, 60, 0));
  render();
  assert(!link.gates());
}
