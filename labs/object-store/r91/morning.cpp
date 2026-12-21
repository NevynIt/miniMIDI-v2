// An intentionally different two-bar destination. R04's real SQC1 writer.
#include "r04/project.hpp"
#include <cassert>
#include <cstdio>

int main() {
  using namespace mini;
  Sequencer s;
  CueTrack track;
  assert(track.span(2 * bar, false));
  assert(track.add({0, CueKind::Tempo, 0, 100000}));
  s.bind(&track);
  assert(s.tempo(100000));
  constexpr int channels[] = {4, 6, 11};
  constexpr int notes[] = {60, 67, 64, 71, 72, 67, 64, 67};
  for (int i = 0; i < 3; ++i) {
    assert(s.pattern({i, 0}, {2 * bar, false}));
    for (int j = i; j < 8; j += 3) {
      auto ch = uint8_t(channels[i]);
      assert(s.add({i, 0}, {j * 4 * step, 0, Midi{uint8_t(192 + ch), 3}}));
      assert(s.add({i, 0},
                   {j * 4 * step, 2 * step, Midi::note(notes[j], 65, ch)}));
    }
  }
  assert(score::save(s, [](const void *p, unsigned n) {
    return fwrite(p, 1, n, stdout) == n;
  }));
}
