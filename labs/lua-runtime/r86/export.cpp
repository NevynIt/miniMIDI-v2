#include "replay.hpp"
#include <cstdio>
int main() {
  puts("frame,cable,status,data1,data2");
  for (unsigned b = 0; b < atlas::blocks; ++b)
    atlas::performance(b, [&](atlas::Midi m) {
      printf("%u,%u,%d,%d,%d\n", b * mm::frames, m.cable, m.status, m.data, m.value);
    });
}
