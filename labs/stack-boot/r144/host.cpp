#include "wire.hpp"
// Independent 1 ms transport for the private browser rehearsal.
#include <chrono>
#include <cstdio>
#include <cstring>
#include <poll.h>
extern "C" const char *control(const char *);
extern "C" void start();
extern "C" const r120::Stereo *advance(unsigned);
int main() {
  using namespace std::chrono;
  start();
  auto origin = steady_clock::now();
  unsigned at = 0;
  for (;;) {
    auto now =
        duration_cast<milliseconds>(steady_clock::now() - origin).count();
    if (now >= 120000)
      return 0;
    while (at < now) {
      advance(1);
      ++at;
    }
    pollfd p{0, POLLIN, 0};
    if (poll(&p, 1, 1) > 0) {
      char cmd[96];
      if (!fgets(cmd, sizeof cmd, stdin))
        return 0;
      cmd[strcspn(cmd, "\r\n")] = 0;
      puts(control(cmd));
      fflush(stdout);
    }
  }
}
