#include "iso.h"
#include <cassert>
#include <cstdio>
#include <cstring>
volatile Iso iso;
#include <scheduler.hpp>
int main() {
  AudioQueue q;
  int16_t b[96]{};
  iso.mode = 1;
  unsigned delivered = 0;
  for (unsigned k = 0; k < 20001; k++) {
    b[0] = k;
    b[95] = -int(k);
    q.push(k, b);
    auto send = [&](int16_t *s) {
      assert(s[0] == int(delivered) && s[95] == -int(delivered));
      delivered++;
      return 192;
    };
    q.run(k & 2047, [](int16_t *) { return -2; });
    q.run(k & 2047, send);
    q.run(k & 2047, send);
  }
  assert(delivered == 20000 && !iso.muted);
  q.run(20003 & 2047, [](int16_t *) { return 192; });
  assert(!iso.muted && iso.consumed==iso.produced);
  q.push(iso.produced,b); q.run(20004&2047,[](int16_t*){return 192;});
  assert(iso.consumed==20002);
  puts("Native ISO scheduler 20000 frames of 192 B, busy retry, duplicate SOF, "
       "wraps, gap recovery passed");
}
