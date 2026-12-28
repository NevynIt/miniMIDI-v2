#include "support.hpp"
#include <cassert>
#include <cstdio>
using namespace scope_demo;

static void block() {
  Pcm capture[2]{}, playback[2]{};
  Track<Pcm, 2, 1> input, output;
  assert(input.prepare(capture) && output.prepare(playback));
  auto rx = input.receive(0);
  assert(rx.data && !input.read());
  rx.data->sample[9] = 1200;
  assert(input.complete(rx.ticket, true));
  Endpoint<MidiWindow> midi(17);
  auto session = midi.attach();
  {
    auto io = midi.access(session);
    assert(io && io->rx.append(0, {0x90, 60, 90}, 7) == Delivery::ok);
    assert(io->rx.append(0, {0x80, 60, 0}, 20) == Delivery::ok);
    assert(process(*input.read(), *output.edit(1), io->rx, io->tx));
    assert(io->tx.size() == 2 && io->tx[0].offset == 7 &&
           io->tx[1].message.release());
    io->rx.clear();
    io->tx.clear();
  }
  assert(midi.detach(session) && !midi.access(session));
  auto tx = output.borrow(1);
  assert(tx.data && tx.data->sample[9] == 600 && !output.edit(1));
  assert(output.complete(tx.ticket, true));
}

int main() {
  using Samples = Lane<std::int16_t>;
  alignas(64) std::int16_t page[1024]{};
  Trace tile{};
  Budget budget{3, 4096};
  assert(!reserve(budget, page, 0, 1, 2));
  assert(reserve(budget, page, 0, 2, 2));
  const auto &frozen = tile.bytes;
  assert(!reserve(budget, frozen, 0, 1, 1));
  assert(reserve(budget, frozen, 1, 1, 1));
  Samples storage(page, 4096);
  Samples::Ticket ticket, echo, other;
  Samples::Request request{};
  assert(storage.submit(1, 2048, ticket) == Status::invalid);
  assert(storage.submit(2048, 2048, ticket) == Status::accepted);
  assert(storage.start(request, echo) == Status::ok);
  assert(request.bytes == 2048 && request.offset == 2048);
  assert(storage.submit(0, 2048, other) == Status::busy);
  Samples::Ready pending{};
  assert(storage.poll(ticket, pending) == Status::pending && !pending.data);
  block();

  Endpoint<Edges> gates(22);
  auto session = gates.attach();
  {
    auto &edges = gates.access(session)->rx;
    assert(pulse(edges, 10, 9) == Status::invalid && !edges.size());
    assert(pulse(edges, 9, 9) == Status::ok);
    assert(edges.append(Kind::gate, 0, 1, 10) == Status::busy);
    assert(draw(edges, tile) && tile.bytes[1] == 64 && tile.bytes[6] == 64);
    assert(!tile.put(32, 0, 1, 1, 1) && !tile.bytes[4] && !tile.bytes[9]);
    edges.clear();
  }
  assert(gates.detach(session));
  Controls<1> knob;
  assert(knob.append(Kind::axis, 2, 65536) == Status::invalid);
  assert(knob.append(Kind::axis, 2, 65535) == Status::ok && knob[0].x == 65535);
  Output screen(frozen, sizeof frozen);
  Output::Ticket screenTicket, screenEcho;
  Output::Request paint{};
  Output::Ready shown{};
  assert(screen.submit(0, sizeof frozen, screenTicket) == Status::accepted);
  assert(screen.start(paint, screenEcho) == Status::ok);
  assert(paint.data == frozen && paint.bytes == 10);
  assert(screen.finish(screenEcho, paint.bytes) == Status::ok);
  assert(screen.poll(screenTicket, shown) == Status::ok && shown.bytes == 10);

  // One simulated adapter return after independent work. No owner progress
  // loop.
  for (unsigned i = 0; i < request.bytes / 2; ++i)
    request.data[i] = i;
  assert(storage.finish(echo, request.bytes) == Status::ok);
  assert(storage.submit(0, 2048, other) == Status::busy);
  {
    Samples::Ready ready{};
    assert(storage.poll(ticket, ready) == Status::ok && ready.bytes == 2048);
    assert(ready.data == page && ready.data[1023] == 1023);
  }
  auto old = echo;
  assert(storage.submit(0, 2048, other) == Status::accepted);
  assert(storage.start(request, echo) == Status::ok);
  assert(storage.finish(old, 2048) == Status::stale);
  request.data[0] = -1;
  assert(storage.finish(echo, 2) == Status::ok);
  Samples::Ready failed{};
  assert(storage.poll(other, failed) == Status::failed && !failed.data &&
         !failed.bytes);
  assert(storage.submit(0, 2048, ticket) == Status::accepted);
  assert(storage.start(request, echo) == Status::ok);
  for (unsigned i = 0; i < request.bytes / 2; ++i)
    request.data[i] = 42;
  assert(storage.finish(echo, 2048) == Status::ok);
  {
    Samples::Ready recovered{};
    assert(storage.poll(ticket, recovered) == Status::ok);
    assert(recovered.data[0] == 42 && recovered.data[1023] == 42);
  }
  assert(storage.submit(0, 2048, ticket) == Status::accepted);
  assert(storage.start(request, echo) == Status::ok);
  // Removal confirmed quiescent.
  assert(storage.fail(echo) == Status::ok);
  Samples::Ready removed{};
  assert(storage.poll(ticket, removed) == Status::failed && !removed.data);
  std::printf(
      "ok range=2048 audio=600 pulse=9 lane=%zu tile=%zu controls=%zu/%zu\n",
      sizeof storage, sizeof tile, sizeof knob, sizeof(Edges));
}
