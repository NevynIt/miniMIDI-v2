// Feed the verified SQP1 payload to the same three-slot sequencer as the kit.
// Export MIDI only. Never run kit HTML, Lua or DSP in the browser preview.
#include "project.hpp"
#include <cstdio>

int main() {
  mini::Sequencer seq;
  if (!studio::loadScore(seq, [](void *dst, unsigned bytes) {
        return std::fread(dst, 1, bytes, stdin) == bytes;
      }) || std::getc(stdin) != EOF)
    return 1;
  seq.attach({nullptr, [](void *, const mini::Output &out) {
    auto m = out.midi;
    if (m.on() || m.off())
      std::printf("%u %u %u %u %u\n", unsigned(out.frame), out.track,
                  m.status, m.a, m.b);
  }});
  seq.play();
  seq.advance(mini::hz * 12);
}
