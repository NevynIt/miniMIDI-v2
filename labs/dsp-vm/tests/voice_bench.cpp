// Hypothesis: the current interpreter costs most when each sample needs many
// dispatches. Native voice blocks plus a programmable mixer should recover
// most of the gap on a six-note instrument. This is a lab fixture, not an ABI.
#include "dsp/vm.hpp"
#include <algorithm>
#include <array>
#ifdef DSP_VOICE_PROBE
#include "pico/stdlib.h"
#else
#include <chrono>
#endif
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>

using namespace dsp;
namespace {
constexpr int N = 64, Voices = 6, Runs = 7, Rate = 48000;
#ifdef DSP_VOICE_PROBE
constexpr int Blocks = 128; // Limit the two audio vectors to 64 KiB total.
double micros() { return double(time_us_64()); }
#else
constexpr int Blocks = 2048;
double micros() {
  using namespace std::chrono;
  return duration<double, std::micro>(steady_clock::now().time_since_epoch()).count();
}
#endif
using Block = std::array<Sample, N>;
using Audio = std::vector<float>;
constexpr int notes[Voices] = {48, 55, 60, 64, 67, 71};
constexpr double ratios[] = {1, 2.5, 5.4, 12, 15};
constexpr double weights[] = {.5, .25, .125, .0625, .03125};
constexpr const char *names[] = {"cpp", "cpp+mixVM", "split", "vm"};

[[noreturn]] void fail(const char *error) {
  std::fprintf(stderr, "ERROR: %s\n", error);
  std::abort();
}
Phase pitch(int voice, int partial) {
  return increment(440. * std::exp2((notes[voice] - 69) / 12.) * ratios[partial], Rate);
}
// The score releases after reaching sustain and completes release before
// the next attack. These are deliberately simple, exactly representable slopes.
Hook event(int block, int v, int playing) {
  if (v >= playing || block < v)
    return Hook::Count;
  switch ((block - v) % 128) {
  case 0:
    return Hook::Attack;
  case 112:
    return Hook::Release;
  default:
    return Hook::Count;
  }
}
template <int Partials> struct Compiled {
  Phase phase[Partials]{}, step[Partials]{};
  Sample level = 0;
  unsigned up = 0, down = 0, tail = 0;
  void render(Sample *dest, Hook h) {
    if (h == Hook::Attack) {
      level = 0;
      up = 512;
      down = 1024;
      tail = 0;
    }
    if (h == Hook::Release)
      tail = 1024;
    for (int i = 0; i < N; i++) {
      if (up) {
        level = add(level, encode(.75 / 512));
        --up;
      } else if (down) {
        level = sub(level, encode(.25 / 1024));
        --down;
      } else if (tail) {
        level = sub(level, encode(.5 / 1024));
        --tail;
      }
      Sample value = 0;
      for (int p = 0; p < Partials; p++) {
        value = add(value, scale(sine(phase[p]), encode(weights[p])));
        phase[p] = advance(phase[p], step[p]);
      }
      dest[i] = scale(scale(value, level), encode(.125));
    }
  }
};
std::unique_ptr<VM> build(const std::string &src) {
  auto result = assemble(src);
  if (!result)
    fail(result.error.c_str());
  return std::make_unique<VM>(std::move(result.program), Rate);
}
std::string program(int voice, int partials) {
  std::string s = R"(.io 0 1
.state level r5 0
.index up r6 0
.index down r7 0
.index tail r8 0
attack:
  mov level,0
  lit up,512
  lit down,1024
  lit tail,0
  ret
release:
  lit tail,1024
  ret
sample:
  jz up,decay
  add level,0.00146484375
  dec up
  jmp wave
decay:
  jz down,fall
  sub level,0.000244140625
  dec down
  jmp wave
fall:
  jz tail,wave
  sub level,0.00048828125
  dec tail
wave:
)";
  for (int p = 0; p < partials; p++) {
    std::string dst = p ? "y" : "x";
    s += "  next " + dst + ",r" + std::to_string(p) + "," + std::to_string(pitch(voice, p)) + "\n";
    s += "  mul " + dst + "," + std::to_string(weights[p]) + "\n";
    if (p)
      s += "  add x,y\n";
  }
  return s + "  mul x,level\n  mul x,0.125\n  write 0,x\n  ret\n";
}
constexpr auto mixSource = R"(.io 6 1
block:
  copy out0,in0
  mix out0,in1
  mix out0,in2
  mix out0,in3
  mix out0,in4
  mix out0,in5
  gain out0,0.75
  ret
)";

template <int Partials> class Instrument {
  Compiled<Partials> compiled[Voices]{};
  std::unique_ptr<VM> voice[Voices], mixer;
  Block audio[Voices]{};
  int running, playing;

public:
  Instrument(int side, int running, int playing) : running(running), playing(playing) {
    if (side != 0)
      mixer = build(mixSource);
    for (int v = 0; v < running; v++) {
      if (side == 3 || (side == 2 && v % 2))
        voice[v] = build(program(v, Partials));
      else
        for (int p = 0; p < Partials; p++)
          compiled[v].step[p] = pitch(v, p);
    }
  }
  // Current VM instances own their output buffers. Copy each finished block
  // to its mix input. A compiled generator can write the same input directly.
  void render(int b, float *out) {
    if (mixer)
      mixer->begin(N);
    for (int v = 0; v < running; v++) {
      const Hook h = event(b, v, playing);
      Sample *dest = mixer ? mixer->buffer(Input + v).data : audio[v].data();
      if (auto &vm = voice[v]) {
        vm->begin(N, h);
        if (!vm->run())
          fail(reason(vm->trace().fault));
        std::copy_n(vm->buffer(Output).data, N, dest);
      } else
        compiled[v].render(dest, h);
    }
    Sample *sum = audio[0].data();
    if (mixer) {
      if (!mixer->run())
        fail(reason(mixer->trace().fault));
      sum = mixer->buffer(Output).data;
    } else {
      for (int v = 1; v < Voices; v++)
        for (int i = 0; i < N; i++)
          sum[i] = add(sum[i], audio[v][i]);
      for (int i = 0; i < N; i++)
        sum[i] = scale(sum[i], encode(.75));
    }
    for (int i = 0; i < N; i++)
      out[i] = float(decode(clip(sum[i])));
  }
  unsigned dispatches() const {
    unsigned n = mixer ? mixer->trace().steps : 0;
    for (auto &vm : voice)
      if (vm)
        n += vm->trace().steps;
    return n;
  }

  void checkEndState() const {
    // At a score boundary a staggered voice has v blocks of release left.
    static_assert(Blocks % 128 == 0);
    for (int v = 0; v < running; ++v) {
      const auto &c = compiled[v];
      auto *r = voice[v] ? voice[v]->state().r.data() : nullptr;
      for (int p = 0; p < Partials; ++p) {
        const auto expected = Phase(uint64_t(pitch(v, p)) * Blocks * N);
        if ((r ? r[p] : c.phase[p]) != expected)
          fail("unexpected oscillator phase");
      }
      const unsigned tail = v < playing ? v * N : 0;
      const auto level = encode(.5 * tail / 1024);
      if ((r ? fromWord(r[5]) : c.level) != level || (r ? r[6] : c.up) || (r ? r[7] : c.down) ||
          (r ? r[8] : c.tail) != tail)
        fail("unexpected envelope state");
    }
  }
};
template <int Partials> void measure(int running, int playing, const Audio &ref) {
  double timings[4][Runs]{};
  unsigned steps[4]{};
  Audio out(ref.size());
  for (int trial = -2; trial < Runs; trial++)
    for (int k = 0; k < 4; k++) {
      const int side = (k + trial + 4) % 4;
      if (running == 1 && side == 2)
        continue;
      Instrument<Partials> instrument(side, running, playing);
      std::fill(out.begin(), out.end(), std::numeric_limits<float>::quiet_NaN());
      // Two untimed passes prime the instruction and data paths. Start the
      // measured score from a fresh instance to guarantee matching phases.
      if (trial < 0) {
        for (int b = 0; b < Blocks; b++) {
          instrument.render(b, out.data() + b * N);
          if (trial == -1)
            steps[side] += instrument.dispatches();
        }
      } else {
        const auto start = micros();
        for (int b = 0; b < Blocks; b++)
          instrument.render(b, out.data() + b * N);
        timings[side][trial] = (micros() - start) / Blocks;
      }
      instrument.checkEndState();
      auto diff = std::mismatch(ref.begin(), ref.end(), out.begin());
      if (diff.first != ref.end()) {
        std::fprintf(stderr, "%s sample %zu: %.9g != %.9g\n", names[side],
                     size_t(diff.first - ref.begin()), *diff.first, *diff.second);
        fail("audio mismatch");
      }
    }
  for (int side = 0; side < 4; side++) {
    if (running == 1 && side == 2)
      continue;
    auto &t = timings[side];
    std::sort(t, t + Runs);
    std::printf("partials=%d running=%d notes=%d %-10s %.3f [%.3f,%.3f] "
                "us/block steps=%.2f\n",
                Partials, running, playing, names[side], t[Runs / 2], t[0], t[Runs - 1],
                double(steps[side]) / Blocks);
  }
}
template <int Partials> Audio reference(int playing) {
  Instrument<Partials> ref(0, playing, playing);
  Audio output(Blocks * N);
  for (int b = 0; b < Blocks; b++)
    ref.render(b, output.data() + b * N);
  ref.checkEndState();
  double energy = 0;
  for (float x : output)
    energy += double(x) * x;
  if (!std::isfinite(energy) || energy < 1)
    fail("silent or invalid reference");
  std::printf("partials=%d notes=%d energy=%.9f\n", Partials, playing, energy);
  return output;
}
} // namespace
int main() {
#ifdef DSP_VOICE_PROBE
  stdio_init_all();
#endif
  std::printf("%s%d phase=%d rate=%d frames=%d blocks=%d runs=%d sizeof(VM)=%zu\n",
              DSP_FIXED ? "Fixed" : "Float", DSP_PRECISION, DSP_PHASE_BITS, Rate, N, Blocks, Runs,
              sizeof(VM));
  measure<1>(6, 6, reference<1>(6));
  measure<5>(6, 6, reference<5>(6));
  const auto solo = reference<5>(1);
  measure<5>(6, 1, solo);
  measure<5>(1, 1, solo);
  std::puts("PASS: all output samples and final states checked, zero render errors");
}
