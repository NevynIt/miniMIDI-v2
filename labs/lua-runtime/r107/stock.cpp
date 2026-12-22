// Run the unmodified producer separately. Compare the entire SHOW waveform.
#include "player.hpp"
#include <cassert>
int main() {
  static r101::Digital io;
  static r97::Speaker<r101::Digital> sink(io);
  static r101::Player<r101::Digital> player(sink);
  player.init();
  assert(player.start(0));
  for (unsigned f = 0; f < r101::endFrame; f += 48) {
    int16_t pcm[96];
    player.render(pcm);
    assert(std::fwrite(pcm, sizeof pcm, 1, stdout) == 1);
  }
}
