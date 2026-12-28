#include "support.hpp"
#include <cassert>
#include <cstdio>
using namespace stage;

// Controller fixture. Completed writes and external verification are inputs.
Grant boot(Worker &node, Id plan, Block first) {
  Ticket t{};
  assert(node.select(77, plan, 3072, t));
  assert(!node.wrote(t, 2048, 1024));
  assert(node.wrote(t, 0, 2048) && !node.ready(t));
  assert(node.wrote(t, 2048, 1024));
  assert(node.ready(t));
  Grant g{};
  assert(!node.start(t, first * 32 + 1, g));
  assert(node.start(t, first * 32, g) && node.live(t));
  return g;
}

void history(Grant g) {
  Route r{g, 10, 2};
  constexpr Reservation lane[] = {{10, 1, 3}};
  assert((admit<64, 4>(r, 3, lane, 63, 512)));
  assert((!admit<64, 2>(r, 3, lane, 63, 512)));
  assert((!admit<64, 4>(r, 3, lane, 65, 512)));
  Sender<64> send(r);
  Receiver<64, 4> receive(r, g.first);
  Payload<64> region[4]{};
  Track<Payload<64>, 4, 0> track;
  assert(track.prepare(region, g.first));
  for (unsigned i = 0; i < 6; ++i) {
    Block b = g.first + i;
    Pcm pcm{};
    pcm.sample[0] = std::int16_t(-100 - int(i));
    Packet<64> message{};
    auto bytes = encode(pcm);
    assert(send.send(b, bytes, message));
    bytes = {};
    assert(receive.receive(message) == Result::ok);
    assert(track.advance(b));
    auto status = receive.take(b, *track.edit());
    assert(status == (i < 2 ? Result::gap : Result::ok));
    // A delayed tap joins at the last cut. Prior frames remain local.
    if (i == 5) {
      assert(sample(*track.read(), 0) == -103);
      assert(sample(*track.read(-2), 0) == -101);
    }
  }
}

void monitor(Worker &meter, Worker &healthy, Grant g, Grant audio) {
  constexpr Reservation lane[] = {{11, 2, 1}, {12, 2, 2}};
  constexpr Reservation collision[] = {{11, 2, 1}, {12, 2, 1}};
  static_assert(!fits(3, collision));
  Route r{g, 11, 3};
  assert((admit<4, 4>(r, 3, lane, 80, 256)));
  assert((!admit<64, 4>(r, 3, lane, 80, 512)));
  Packet<4> delayed{};
  {
    Sender<4> send(r);
    Receiver<4, 4> rx(r, g.first + 3);
    Pcm input{};
    input.sample[0] = 32767;
    input.sample[31] = -32768;
    Packet<4> next{};
    assert(send.send(g.first, rails(input), delayed));
    assert(send.send(g.first + 1, rails(input), next));
    assert(rx.receive(next) == Result::ok &&
           rx.receive(next) == Result::duplicate);
    Payload<4> view{{255}};
    assert(rx.take(g.first + 3, view) == Result::gap && !view.bytes[0]);
    assert(rx.receive(delayed) == Result::late);
    assert(rx.take(g.first + 4, view) == Result::ok);
    assert(view.bytes[0] == 1 && view.bytes[3] == 128);
    assert(!send.send(g.first, rails(input), next));
    Ticket blocked{};
    assert(!meter.select(77, 99, 3072, blocked));
    assert(meter.isolate(g.ticket));
  }
  // Withdraw the old lease, retire its state, then use an independent slot.
  assert(healthy.live(audio.ticket));
  Grant replacement = boot(meter, 99, g.first + 16);
  assert(!meter.live(g.ticket) && !meter.isolate(g.ticket));
  assert(replacement.ticket.generation == g.ticket.generation + 1);
  Route fresh{replacement, 11, 3};
  Receiver<4, 4> rx(fresh, replacement.first + 3);
  assert(rx.receive(delayed) == Result::stale);
  Sender<4> send(fresh);
  Packet<4> valid{};
  Pcm quiet{};
  assert(send.send(replacement.first, rails(quiet), valid));
  auto obsolete = valid;
  obsolete.ticket.generation = g.ticket.generation;
  assert(rx.receive(obsolete) == Result::stale);
  auto distant = valid;
  distant.source += 4;
  assert(rx.receive(distant) == Result::early);
  assert(rx.receive(valid) == Result::ok);
  Payload<4> view{};
  assert(rx.take(replacement.first + 3, view) == Result::ok && !view.bytes[0]);
  assert(meter.isolate(replacement.ticket));
}

int main() {
  constexpr Grant grant{{77, 1, 1, 10}, 8};
  constexpr Reservation first[] = {{10, 1, 3}}, second[] = {{10, 1, 1}};
  static_assert(fits(3, first) && fits(3, second));
  constexpr Route alias[] = {{grant, 10, 2}, {grant, 10, 3}};
  constexpr Route repaired[] = {{grant, 10, 2}, {grant, 11, 3}};
  static_assert(!distinct(alias) && distinct(repaired));
  Worker audio(1), meter(2), spare(3);
  constexpr Block start = (Block{1} << 32) + 8;
  auto a = boot(audio, 10, start);
  auto b = boot(meter, 11, start);
  Ticket missing{};
  assert(spare.select(77, 12, 3072, missing));
  assert(!spare.ready(missing) && spare.isolate(missing));
  assert(!spare.wrote(missing, 0, 2048));
  history(a);
  monitor(meter, audio, b, a);
  auto c = boot(spare, 12, start + 32);
  assert(c.ticket.generation == 2 && audio.live(a.ticket));
  assert(spare.isolate(c.ticket) && audio.isolate(a.ticket));
  std::printf("ok nodes=4 lead=2/3 tx=%zu pcm=%zu map=%zu worker=%zu\n",
              sizeof(Sender<64>), sizeof(Receiver<64, 4>),
              sizeof(Receiver<4, 4>), sizeof(Worker));
}
