#include "dsp/vm.hpp"
#include <chrono>
#include <iostream>
#include <cmath>
#include <cstdlib>
#include <algorithm>
using namespace dsp;
// Claim under test: a block gain amortizes dispatch compared to a sample loop.
// Include the same planar float I/O and conversion on all paths.
int main() {
  constexpr int N = 128, runs = 7, blocks = 6000;
  auto sample = assemble(".io 1 1\nsample:\nread x,0\nmul x,0.625\nwrite 0,x\nret");
  auto block = assemble(".io 1 1\nblock:\ncopy out0,in0\ngain out0,0.625\nret");
  if (!sample || !block)
    return 2;
  VM vm[]{VM(std::move(sample.program)), VM(std::move(block.program))};
  float in[N], out[N], expected[N];
  const float *ins[] = {in};
  float *outs[] = {out};
  for (int i = 0; i < N; i++)
    in[i] = .9f * std::sin(i * .1f);
  auto run = [&](int side) {
    if (side == 2) {
      for (int j = 0; j < N; j++)
        out[j] = float(decode(scale(encode(in[j]), encode(.625))));
    } else if (!vm[side].process(ins, outs, N))
      std::abort();
  };
  run(2);
  std::copy_n(out, N, expected);
  double timings[3][runs] = {}, check[3] = {};
  int misses[3] = {};
  using Clock = std::chrono::steady_clock;
  for (int trial = -1; trial < runs; trial++)
    for (int k = 0; k < 3; k++) {
      int side = (k + trial + 3) % 3;
      for (int i = 0; i < blocks; i++) {
        in[0] = float(i % 128) / 128;
        auto start = Clock::now();
        run(side);
        auto ns = std::chrono::duration<double, std::nano>(Clock::now() - start).count();
        if (trial >= 0) {
          timings[side][trial] += ns / (1000 * blocks);
          misses[side] += ns > 1e9 * N / 48000;
          check[side] += out[i % N];
        }
        if (out[0] != float(decode(scale(encode(in[0]), encode(.625)))) ||
            !std::equal(out + 1, out + N, expected + 1))
          std::abort();
      }
    }
  for (int k = 0; k < 3; k++) {
    if (check[k] != check[2] || !check[k])
      return 3;
    auto &v = timings[k];
    std::sort(v, v + runs);
    std::cout << (k == 0   ? "sample"
                  : k == 1 ? "block"
                           : "native")
              << " us/block " << v[3] << " [" << v[0] << ", " << v[6] << "] misses " << misses[k]
              << " checksum " << check[k] << "\n";
  }
}
