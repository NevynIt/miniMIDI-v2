#include "song.hpp"

namespace song {
// Preserve the file order at equal timestamps. A loop lasts at least 32
// frames so each prepared cue can enter this batch at most once.
void sequence(i32* s, Batch& batch) {
  i32 pos = s[Position], next = s[NextEvent];
  batch.count = 0;
  for (i32 i = 0; i < i32(mm::frames); ++i) {
    while (next < s[EventCount] && s[Events + 2 * next] == pos) {
      batch.events[batch.count++] = {i, s[Events + 2 * next + 1]};
      ++next;
    }
    if (++pos == s[Length]) {
      pos = 0;
      next = 0;
    }
  }
  s[Position] = pos;
  s[NextEvent] = next;
}
}
