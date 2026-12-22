#include "rack.hpp"
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdio>
using namespace mm159;
int main() {
  using Clock = std::chrono::steady_clock;
  for (unsigned i = 0; i < unsigned(Sound::Count); ++i) {
    auto sound = Sound(i);
    auto p = stock(sound);
    char path[96];
    std::snprintf(path, sizeof path, "build-r159/%s.m159", name(sound));
    auto f = std::fopen(path, "wb");
    assert(f);
    assert(std::fwrite(p, 1, sizeof *p, f) == sizeof *p);
    std::fclose(f);
    f = std::fopen(path, "rb");
    assert(f);
    Patch program;
    assert(std::fread(&program, 1, sizeof program, f) == sizeof program);
    std::fclose(f);
    assert(!std::memcmp(&program, p, sizeof program));
    Rack<4, 3> player;
    assert(player.load(1, &program, sizeof program) == Status::ok);
    unsigned checksum = 0;
    Sample out[96];
    double jobs[2000];
    for (unsigned j = 0; j < 2100; j++) {
      if (j % 64 == 0) {
        player.panic();
        for (int k : {48, 55, 60, 67})
          assert(player.send({player.frame(), 1, 0x90, uint8_t(k), 91}) == Status::ok);
      }
      auto begin = Clock::now();
      player.render(out, 48);
      auto end = Clock::now();
      if (j >= 100)
        jobs[j - 100] = std::chrono::duration<double, std::micro>(end - begin).count();
      for (auto x : out)
        checksum = checksum * 33 + uint16_t(x);
    }
    std::sort(jobs, jobs + 2000);
    std::printf("%-10s %.3f %.3f %.3f %08x\n", name(sound), jobs[999], jobs[1979], jobs[1999],
                checksum);
  }
}
