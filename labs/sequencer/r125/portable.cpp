// One existing transport and Patchbay. Allocate one tap and one spare take.
// Apply to the single, already merged sink block. Runs on the audio owner.
#include "hesitation.hpp"
#include "phrase.hpp"

namespace {
r125::Memory tap;
r125::Phrase saved;
mini::Take<16> duet;
} // namespace

void startTap() {
  tap.begin({0, 0, 0, 120000});
}
bool recordBlock(const patchbay::Block &in, unsigned f, r125::Inputs ports) {
  if (!r125::capture(tap, f, in, 48, ports)) return false;
  unsigned next = f + 48;
  if (next % r125::barFrames == 0)
    tap.boundary({next, mini::Tick(next) * r125::ticks, next / r125::barFrames, 120000});
  return true;
}
bool keepPhrase() {
  return tap.keepEight(saved).status == mini::Recovery::Ready;
}
bool buildTrade() {
  return r125::trade(saved.take, duet);
}
bool loadReply(mini::Sequencer &seq, mini::Target target, mini::Id (&ids)[4]) {
  r125::Line line;
  return line.read(saved.take, r125::Delta) && line.place(seq, target, ids);
}

#ifndef __arm__
#include <cassert>
#include <cstdio>

int main() {
  using namespace r125;
  patchbay::Block block;
  // A dropped packet, bad offset, unexpected port or cable breaks the
  // window. Failed recovery leaves the last successful take intact.
  for (int fault = 0; fault <= 4; ++fault) {
    startTap();
    assert(!keepPhrase());
    for (unsigned f = 0; f < length; f += 48) {
      block = {};
      if (f == 48 && fault) {
        block.count = 1;
        block.events[0] = {0, 144, 62, 95, 0, Played};
        if (fault == 1) block.dropped = 1;
        if (fault == 2) block.events[0].offset = 48;
        if (fault == 3) block.events[0].origin = 3;
        if (fault == 4) block.events[0].cable = 1;
        assert(!recordBlock(block, f, {}));
      } else
        assert(recordBlock(block, f, {}));
    }
    assert(keepPhrase() == !fault);
    assert(saved.take.length() == length && !saved.take.size() && !buildTrade());
  }
  startTap();
  const Inputs live{14, 6, 20};
  assert(live.lane(14) == Played && live.lane(6) == Grid && live.lane(20) == Delta);
  assert(live.lane(4) == patchbay::none);
  for (unsigned f = 0; f < length; f += 48) {
    block = {};
    constexpr unsigned at[] = {390000, 420000, 438000, 468000};
    for (auto on : at) {
      if (f == on) {
        block.count = 1;
        block.events[0] = {1, 144, 74, 95, 0, live.delta};
      } else if (f == on + 12000) {
        block.count = 1;
        block.events[0] = {0, 128, 74, 0, 0, live.delta};
      }
    }
    assert(recordBlock(block, f, live));
  }
  assert(keepPhrase() && saved.take.size() == 8);
  assert(saved.take.row(0)->event.frame == 390001 && saved.take.row(0)->event.message.source == Delta);
  mini::Sequencer seq;
  mini::Id ids[4]{};
  assert(loadReply(seq, {2, 4}, ids) && !loadReply(seq, {2, 4}, ids));
  mini::Row row{};
  assert(seq.rows() == 4 && seq.row(0, row) && row.event.at == 6001 * ticks &&
         row.event.gate == 11999 * ticks);
  startTap();
  assert(!keepPhrase() && saved.take.size() == 8);
  std::printf("Host bytes  Memory %zu  Phrase %zu  Duet %zu\n", sizeof tap, sizeof saved, sizeof duet);
}
#endif
