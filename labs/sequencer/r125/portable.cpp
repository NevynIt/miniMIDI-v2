// One existing transport and Patchbay. Allocate one tap and one spare take.
// Apply to the single, already merged sink block. Runs on the audio owner.
#include "phrase.hpp"

namespace {
r125::Memory tap;
r125::Phrase saved;
mini::Take<16> duet;
} // namespace

void startTap() {
  tap.begin({0, 0, 0, 120000});
}
bool recordBlock(const patchbay::Block &in, unsigned f) {
  if (!r125::capture(tap, f, in, 48)) return false;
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
  // Crossing a missing packet invalidates a recovery, even when the previous
  // take was good. A short frame never jumps to the end of the current block.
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
        assert(!recordBlock(block, f));
      } else
        assert(recordBlock(block, f));
    }
    assert(keepPhrase() == !fault);
    assert(saved.take.length() == length && !saved.take.size() && !buildTrade());
  }
  std::printf("Host bytes  Memory %zu  Phrase %zu  Duet %zu\n", sizeof tap, sizeof saved, sizeof duet);
}
#endif
