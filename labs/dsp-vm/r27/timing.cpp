// Optional wall-clock comparison on the build host. Excludes assembly and file IO.
#include "api.hpp"
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <vector>

using namespace undertow;
using Clock = std::chrono::steady_clock;

int main() {
  std::puts("policy,take,blocks,meanUs,p99Us,maxUs,over1ms");
  for (int pass = 0; pass <= 5; ++pass) {
    for (unsigned w : {1u, 48u}) {
      assert(reset_take(0, 1) == 29);
      assert(patch_take(1, 120, w, 2, 117, w, 3, 52, w, 60, 1) == 0);
      std::vector<double> jobs(End / 48);
      for (auto &us : jobs) {
        auto start = Clock::now();
        auto *rows = pull_take(48);
        us = std::chrono::duration<double, std::micro>(Clock::now() - start).count();
        assert(rows);
      }
      assert(!clipped());
      if (!pass)
        continue;
      std::sort(jobs.begin(), jobs.end());
      double sum = 0;
      unsigned over = 0;
      for (double t : jobs) {
        sum += t;
        over += t > 1000;
      }
      std::printf("%s,%d,%u,%.3f,%.3f,%.3f,%u\n", w == 1 ? "live" : "all48", pass,
                  unsigned(jobs.size()), sum / jobs.size(), jobs[jobs.size() * 99 / 100 - 1],
                  jobs.back(), over);
    }
  }
}
