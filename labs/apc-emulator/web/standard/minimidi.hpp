// miniMIDI module interface v1 · C++17 · study-v1-q15
// One translation unit per module. No dependency on system headers.
#ifndef MINIMIDI_MODULE_V1_HPP
#define MINIMIDI_MODULE_V1_HPP

namespace minimidi {
using Sample = short;
constexpr unsigned frames = 32;
constexpr unsigned keys = 128;
constexpr unsigned sampleRate = 48000;
constexpr unsigned stateWords = 64;
constexpr int one = 1024;    // 1.0 in Q10

struct Window {
  Sample audio[frames];      // signed Q15
  unsigned char notes[keys]; // held velocity, 0 = released
  int value;                 // signed Q10
};

struct Block {
  const Window *a, *b;       // read only
  Window *out, *second;
  int p[4];                  // signed Q10 controls in declared order
  int *state;                // 64 zeroed words per instance, retained across calls

  template<unsigned I> int control() const noexcept {
    static_assert(I < 4, "Control index must be 0..3");
    return p[I] / one;       // integer part, rounded towards zero
  }
  template<unsigned I> int& word() const noexcept {
    static_assert(I < stateWords, "State index must be 0..63");
    return state[I];
  }
};

static_assert(sizeof(Window) == 196 && sizeof(int) == 4 && sizeof(Sample) == 2,
              "Expected 16-bit samples and 32-bit words");
static_assert(sizeof(void*) != 4 || sizeof(Block) == 36, "Invalid 32-bit block layout");

template<class Derived>
struct Module {
  using Block = minimidi::Block;
  using Sample = minimidi::Sample;
  static constexpr unsigned frames = minimidi::frames;
  static constexpr unsigned keys = minimidi::keys;
  static constexpr unsigned sampleRate = minimidi::sampleRate;
  static constexpr int one = minimidi::one;

  static constexpr int limit(int x, int lo, int hi) noexcept {
    return x < lo ? lo : x > hi ? hi : x;
  }
  static constexpr Sample clip(int x) noexcept {
    return static_cast<Sample>(limit(x, -32768, 32767));
  }
  static void copyNotes(const Window* src, Window* dest) noexcept {
    for (unsigned k = 0; k < keys; ++k) dest->notes[k] = src->notes[k];
  }

  __attribute__((always_inline)) static void run(Block& block) noexcept {
    // Check the signature at compile time. The call itself is direct.
    using Process = void (Derived::*)(Block&) noexcept;
    constexpr Process check = &Derived::process;
    (void)check;
    Derived instance{};
    (void)static_cast<Module&>(instance);
#ifdef __clang__
    [[clang::always_inline]]
#endif
    instance.process(block);
  }
};
} // namespace minimidi

// A benchmark embeds several independent modules in separate namespaces.
#ifdef MINIMIDI_BENCHMARK
#define MINIMIDI_ENTRY static __attribute__((noinline))
#else
#define MINIMIDI_ENTRY extern "C"
#endif

#define MINIMIDI_MODULE(Type)                                            \
  MINIMIDI_ENTRY void rack_process(::minimidi::Block& block) noexcept {   \
    ::minimidi::Module<Type>::run(block);                                \
  }

#endif
