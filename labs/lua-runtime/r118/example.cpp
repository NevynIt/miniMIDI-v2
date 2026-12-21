#include "fixture.hpp"
#include <cstdio>
#include <cstdlib>
static demo::Band band;
int main() {
  // @ commands are local test controls on stdin only. Never route them to CDC.
  char line[256];
  while (std::fgets(line, sizeof line, stdin)) {
    if (line[0] != '@') {
      const char *reply = band.input(line);
      std::fputs(*reply ? reply : "partial\n", stdout);
    } else {
      switch (line[1]) {
      case '+':
        band.connect(true);
        break;
      case '-':
        band.connect(false);
        break;
      case '!':
        band.panic();
        break;
      case 'v':
        band.grant = std::atoi(line + 2);
        break;
      case 'e':
        band.console.changed();
        break;
      default:
        for (int i = std::atoi(line + 1); i > 0; --i)
          band.tick();
      }
      std::printf("%u %u %u %u %u %08x %u\n", band.block, band.attacks, band.releases, band.first,
                  band.key, band.hash, band.music.drops);
    }
    std::fflush(stdout);
  }
}
