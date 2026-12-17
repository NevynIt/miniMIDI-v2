#include "dsp/vm.hpp"
#include "fm.hpp"
#include <algorithm>
#include <array>
#ifdef FM_PICO
#include "hardware/structs/timer.h"
#include "pico/stdlib.h"
#include "programs.inc"
static uint32_t tick() { return time_us_32(); }
extern "C" {
// Bare-metal RAM startup has no CRT shared object handle.
void *__dso_handle = nullptr;
volatile uint32_t results[32];
}
constexpr int blocks = 24;
#else
#include <chrono>
#include <cstdio>
#include <fstream>
static uint32_t tick() {
  using namespace std::chrono;
  return duration_cast<microseconds>(steady_clock::now().time_since_epoch())
      .count();
}
constexpr int blocks = 1024;
#endif

#if FM_GROUP
constexpr int vmBase = 8;
#else
constexpr int vmBase = 0, FM_BITS = 24;
constexpr bool FM_ROUND = false;
#endif
static_assert(DSP_FIXED && DSP_PRECISION == 16 && DSP_PHASE_BITS == 32);
struct Report {
  uint32_t script = 0, native = 0, mismatches = 0, checksum = 0, steps = 0;
};
template <int A> bool compare(const uint8_t *bytes, size_t size, Report &out) {
  auto decoded = dsp::load(bytes, size);
  if (!decoded)
    return false;
  auto vm = std::make_unique<dsp::VM>(std::move(decoded.program), 48000);
  // Moving the group must not change its output or touch neighbouring
  // registers.
  constexpr int base = 8, frames = 64;
  std::array<fm::Word, 64> bank;
  bank.fill(0x519cc1u);
  auto r = bank.data() + base;
  std::copy_n(fm::initial, fm::count, r);
  for (int n = 0; n < blocks; ++n) {
    fm::Sample samples[frames];
    auto start = tick();
    vm->begin(frames);
    if (!vm->run())
      return false;
    out.script += tick() - start;
    out.steps = vm->trace().steps;
    auto values = vm->buffer(dsp::Output);
    start = tick();
    for (auto &v : samples)
      v = fm::next<A, FM_BITS, FM_ROUND, true>(r);
    out.native += tick() - start;
    for (int j = 0; j < frames; j++) {
      out.mismatches += values.data[j] != samples[j];
      out.checksum = out.checksum * 31u + uint16_t(samples[j]);
    }
    for (int j = 0; j < fm::count; j++)
      out.mismatches += vm->state().r[vmBase + j] != r[j];
    for (int j = 0; j < 64; j++)
      if (j < base || j >= base + fm::count)
        out.mismatches += bank[j] != 0x519cc1u;
  }
  return !out.mismatches && out.checksum;
}
#ifdef FM_PICO
template <int A, size_t N> void probe(int index, const uint8_t (&code)[N]) {
  Report o;
  bool ok = compare<A>(code, N, o);
  volatile uint32_t *p = results + 4 + index * 7;
  p[0] = A;
  p[1] = ok;
  p[2] = o.script;
  p[3] = o.native;
  p[4] = o.mismatches;
  p[5] = o.checksum;
  p[6] = o.steps;
}
int main() {
  timer_hw->dbgpause = 2;
  results[0] = 0;
  results[1] = blocks;
  probe<1>(0, fm1);
  probe<5>(1, fm5);
  probe<32>(2, fm32);
  results[0] = 0x1234abcd;
  while (true)
    tight_loop_contents();
}
#else
template <int A> bool fixture(const char *dir) {
  std::ifstream input(std::string(dir) + "/fm" + std::to_string(A) + ".dsp");
  std::string source((std::istreambuf_iterator<char>(input)), {});
  auto compiled = dsp::assemble(source);
  if (!compiled) {
    fprintf(stderr, "%s\n", compiled.error.c_str());
    return false;
  }
  auto bytes = dsp::save(compiled.program);
  Report o;
  bool ok = compare<A>(bytes.data(), bytes.size(), o);
  printf("FM%d %u steps/block, %u mismatches, checksum %08x, script %.3f us, "
         "native %.3f us\n",
         A, o.steps, o.mismatches, o.checksum, double(o.script) / blocks,
         double(o.native) / blocks);
  return ok;
}
int main(int argc, char **argv) {
  return argc == 2 && fixture<5>(argv[1]) && fixture<1>(argv[1]) &&
                 fixture<32>(argv[1])
             ? 0
             : 1;
}
#endif
