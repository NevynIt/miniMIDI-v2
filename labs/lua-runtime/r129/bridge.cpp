// Test transport for close.py only. The native instrument has no dependency
// on a browser clock. Stdin EOF models link loss at the next control block.
#include "learned.hpp"
#include "transport.hpp"
#include <cassert>
#include <chrono>
#include <poll.h>
#include <thread>
#include <unistd.h>

using namespace rehearsal;
static Band liveBand;
static Band control;
using Clock = std::chrono::steady_clock;

int main() {
  char line[64];
  assert(std::fgets(line, sizeof line, stdin));
  auto &b = liveBand;
  assert(std::sscanf(line, "%d,%d,%d", &b.edit[0], &b.edit[1], &b.edit[2]) == 3);
  assert(b.edit[0] == 14 && b.edit[1] == -9 && b.edit[2] == 24);
  b.detachAt = end;
  for (unsigned f = 0; f < closeFrame; f += 48)
    b.block(Run::Guest);
  assert(b.held(0) && b.held(2) && b.m.pedal[0] && b.m.pedal[2]);
  assert(b.motion.writing(browser) && b.reed.x == 106);
  std::printf("Held D4 on two sources, Send X 106, tone 44, draft open at %u\n", b.rig.frame);
  std::fflush(stdout);
  // Pace the observation window from the local clock. The simulated audio
  // owner never waits on the editor. After loss run offline at full speed.
  const auto start = Clock::now();
  unsigned lost = 0;
  while (b.rig.frame < end) {
    auto f = b.rig.frame;
    if (!lost) {
      assert(f < 840000);
      pollfd fd{STDIN_FILENO, POLLIN, 0};
      if (::poll(&fd, 1, 0) > 0) {
        char c;
        assert(::read(STDIN_FILENO, &c, 1) == 0);
        lost = f;
        const auto *v = b.held(0);
        assert(v && !v->down && b.held(2));
        auto phase = v->phase;
        b.disconnect();
        assert(!b.connected && !b.motion.owner() && !b.held(2) && !b.m.pedal[2]);
        assert(b.m.pedal[0] && b.held(0) == v && phase == v->phase);
        assert(b.reed.x == 106 && b.reed.tone == 44);
      }
    }
    b.block(Run::Guest);
    if (!lost)
      std::this_thread::sleep_until(start + std::chrono::milliseconds((f - closeFrame) / 48 + 1));
    if (f >= closeFrame && f < 840000) assert(b.held(0));
    if (f == 840000) assert(!b.held(0) && !b.m.pedal[0]);
  }
  assert(lost > closeFrame && lost < 840000 && !std::memcmp(&b.motion.saved(), &learned, sizeof learned));
  assert(b.motion.revision() == 1 && b.gates == b.releases && !b.m.drops);
  // Independent full replay at the observed loss point.
  control.detachAt = lost;
  while (control.rig.frame < end)
    control.block(Run::Guest);
  assert(control.rig.hash == b.rig.hash && control.noteHash == b.noteHash);
  std::printf(
      "Stream closed at frame %u, %u blocks advanced while attached. Guest released, local Reed kept.\n",
      lost, (lost - closeFrame) / 48);
  std::printf("Local pedal up at 840000. Two more full passes. Revision %u, %u/%u note pairs, PCM %08x "
              "matches offline replay.\n",
              b.motion.revision(), b.gates, b.releases, b.rig.hash);
  b.stop(true);
  for (auto value : b.rig.pcm)
    assert(!value);
  assert(!b.motion.enabled() && b.m.panic);
}
