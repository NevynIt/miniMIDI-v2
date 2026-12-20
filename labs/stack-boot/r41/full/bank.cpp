#include "bank.hpp"
#include "song.hpp"
#include <cstdio>
static int16_t pcm[88 * 8192];
int main() {
  for (unsigned i = 0; i < 352; i++)
    sampleBlock(i, (uint8_t *)pcm + i * 4096);
  std::fwrite(pcm, 1, sizeof pcm, stdout);
  std::fprintf(stderr, "#define SONG48 0x%08xu\n#define SONG60 0x%08xu\n",
               mix(pcm, 48), mix(pcm, 60));
}
