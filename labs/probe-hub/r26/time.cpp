#include <initializer_list>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cassert>

extern "C" {
void warm(unsigned flood);
int begin_run(unsigned enabled);
void tick();
int analyze();
unsigned digest();
int complete();
}

using Clock = std::chrono::steady_clock;
int main() {
  constexpr unsigned Runs = 48, Slots = 256;
  int64_t elapsed[Slots];
  for (unsigned burst : {0u, 1u}) {
    warm(burst);
    for (int r = -8; r < int(Runs); ++r) {
      for (int order = 0; order < 2; ++order) {
        const int enabled = (r & 1) ^ order;
        const int armed = begin_run(enabled);
        assert(armed);
        int64_t combined = 0;
        bool ok = true;
        for (auto &dt : elapsed) {
          auto start = Clock::now();
          tick();
          dt = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
          if (enabled && &dt == &elapsed[Slots - 1]) {
            ok = analyze();
            combined = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
          }
        }
        assert(ok);
        const int hash = complete();
        assert(hash >= 0);
        if (r < 0)
          continue;
        std::printf("%u %d %d %u %d %lld", burst, r, enabled, digest(), hash, (long long)combined);
        for (auto dt : elapsed)
          std::printf(" %lld", (long long)dt);
        std::puts("");
      }
    }
  }
}
