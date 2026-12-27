#include "clock.h"
#include "mm160.hpp"
#include <cassert>
#include <cstdio>

int main() {
  mini::Sequencer straight, live;
  straight.play();
  live.play();
  frame_source source;
  assert(frame_start(&source, 11, 0, 48000));
  for (unsigned i = 0; i < 6000; ++i) {
    frame_tick t;
    assert(frame_next(&source, &t));
    assert(t.epoch == 11 && t.block.first == i * 32u);
    assert(mm160::position(live).frame == t.block.first);
    assert(mm160::position(straight).frame == t.block.first);
    if (i == 500) assert(live.tempo(60000));
    if (i == 1000) {
      assert(live.transport().position != straight.transport().position);
      assert(live.seek(0));
    }
    if (i == 1500) live.stop();
    if (i == 2000) {
      assert(!live.transport().playing);
      assert(live.tempo(180000));
      live.play();
    }
    straight.advance(t.block.frames);
    live.advance(t.block.frames);
  }
  assert(live.transport().frame == 192000 && straight.transport().frame == 192000);
  std::puts("PASS 6000 blocks with tempo changes, seek, stop and play alongside straight playback");
}
