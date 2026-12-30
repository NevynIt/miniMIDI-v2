// miniMIDI native study v2 · C++17 · no standard library required.
#ifndef MINIMIDI_NATIVE_MODULE_HPP
#define MINIMIDI_NATIVE_MODULE_HPP
#include "abi.hpp"

#ifndef MM_FORMAT
#error "Compile every source with MM_FORMAT=1 (Q15), 2 (Float32) or 3 (Float16)"
#endif

namespace mm {
static_assert(MM_FORMAT >= Q15 && MM_FORMAT <= F16, "Unknown MM_FORMAT");
static_assert(sizeof(short) == 2 && sizeof(float) == 4, "Expected 16-bit short and binary32 float");
constexpr Format format = static_cast<Format>(MM_FORMAT);
constexpr u32 keys = 128, controls = 4, stateWords = 256, fileCount = 2;

enum Status : i32 {
  Ok = 0, BadABI = -1, BadFormat = -2, BadOp = -3, BadCommand = -4, BadValue = -5
};

// Binary16 storage. Use explicit conversions so targets need no native half ABI.
struct Half { unsigned short bits; };

namespace detail {
inline float unpack(Half h) {
  const u32 sign = (h.bits & 0x8000u) << 16;
  u32 exponent = (h.bits >> 10) & 31u, mantissa = h.bits & 1023u;
  if (exponent == 31) {
    exponent = 255;
  } else if (exponent) {
    exponent += 112;
  } else if (mantissa) {
    exponent = 113;
    while (mantissa < 1024) {
      --exponent;
      mantissa <<= 1;
    }
    mantissa -= 1024;
  }
  const u32 bits = sign | (exponent << 23) | (mantissa << 13);
  float value;
  __builtin_memcpy(&value, &bits, sizeof(value));
  return value;
}

inline Half pack(float value) {
  u32 bits;
  __builtin_memcpy(&bits, &value, sizeof(bits));
  const u32 sign = (bits >> 16) & 0x8000u;
  const u32 exponent = (bits >> 23) & 255u;
  const u32 mantissa = bits & 0x7fffffu;
  u32 magnitude;
  if (exponent > 142) {
    magnitude = exponent == 255 && mantissa ? 0x7e00u : 0x7c00u; // quiet NaN or infinity
  } else if (exponent < 102) {
    magnitude = 0;
  } else {
    // Restore the hidden bit for subnormals. Round once, nearest, ties to even.
    const u32 shift = exponent < 113 ? 126 - exponent : 13;
    const u32 raw = exponent < 113 ? 0x800000u | mantissa : ((exponent - 112) << 23) | mantissa;
    const u32 halfway = 1u << (shift - 1);
    magnitude = (raw + halfway - 1 + ((raw >> shift) & 1u)) >> shift;
  }
  return Half{static_cast<unsigned short>(sign | magnitude)};
}
} // namespace detail

#if MM_FORMAT == 1
using Sample = short;
constexpr float to_float(Sample v) { return v * (1.0f / 32768); }
// The caller guarantees -1 <= v < 1. Truncate toward zero.
constexpr Sample from_float(float v) { return static_cast<Sample>(v * 32768); }
#elif MM_FORMAT == 2
using Sample = float;
constexpr float to_float(Sample v) { return v; }
constexpr Sample from_float(float v) { return v; }
#else
using Sample = Half;
inline float to_float(Sample v) { return detail::unpack(v); }
inline Sample from_float(float v) { return detail::pack(v); }
#endif

// Explicit policy for normalized audio. NaN becomes silence.
inline Sample clip_sample(float v) {
  constexpr float peak = format == Q15 ? 32767.0f / 32768 : 1.0f;
  return from_float(v != v ? 0 : v < -1 ? -1 : v > peak ? peak : v);
}

// The ABI stores bytes. Fixed-size copies avoid aliasing or inventing a Sample[]
// lifetime there. Index only within [0, frames). Never retain views across calls.
class AudioWindow {
  u8* data;
  class Reference {
    u8* p;
  public:
    explicit Reference(u8* ptr) : p(ptr) {}
    operator Sample() const {
      Sample v;
      __builtin_memcpy(&v, __builtin_assume_aligned(p, alignof(Sample)), sizeof(v));
      return v;
    }
    Reference& operator=(Sample v) {
      __builtin_memcpy(__builtin_assume_aligned(p, alignof(Sample)), &v, sizeof(v));
      return *this;
    }
    Reference& operator=(const Reference& other) { return *this = Sample(other); }
  };
public:
  explicit AudioWindow(Audio* a) : data(a ? a->bytes : nullptr) {}
  explicit operator bool() const { return data != nullptr; }
  Reference operator[](u32 i) { return Reference(data + i * sizeof(Sample)); }
  Sample operator[](u32 i) const { return Reference(data + i * sizeof(Sample)); }
};

class FileView {
  const File& source;
  bool readable;
public:
  explicit FileView(const File& f, bool enabled = true) : source(f), readable(enabled) {}
  u32 size() const { return readable ? source.size : 0; }
  bool valid() const { return readable && size() <= sizeof(source.bytes); }
  const u8* read(u32 offset, u32 count) const {
    if (!valid() || offset > size() || count > size() - offset) return nullptr;
    return source.bytes + offset;
  }
};

template<class Derived>
class Module {
  Frame* current;

public:
  Frame& frame() const { return *current; }
  u32 block() const { return frame().block; }
  u32 micros() const { return frame().micros; }
  u32 buttons() const { return frame().buttons; }
  void leds(u32 mask) { frame().leds = mask; }
  void result(i32 value) { frame().result = value; }

  i32* state() const { return frame().state; }
  i32* params() const { return frame().params; }
  template<u32 N> i32& word() const {
    static_assert(N < stateWords, "State index out of range");
    return state()[N];
  }
  template<u32 N> i32& control() const {
    static_assert(N < controls, "Control index out of range");
    return params()[N];
  }

  // Check a dynamic binding once, before the loop. Static bindings check at build time.
  AudioWindow audio(u32 n) const {
    return AudioWindow(n < audioCount ? &frame().audio[n] : nullptr);
  }
  template<u32 N> AudioWindow audio() const {
    static_assert(N < audioCount, "Audio index out of range");
    return audio(N);
  }
  u8* midi(u32 n) const {
    return n < midiCount ? frame().midi[n].notes : nullptr;
  }
  template<u32 N> u8* midi() const {
    static_assert(N < midiCount, "MIDI index out of range");
    return midi(N);
  }
  template<u32 N> FileView file() const {
    static_assert(N < fileCount, "File index out of range");
    return FileView(frame().files[N], frame().op == Init || frame().op == Service);
  }

  // Override any of these in Derived. A new facade binds the same instance
  // frame on each invocation. Only the frame persists.
  int init() { return Ok; }
  int process() { return Ok; }
  int service() { return Ok; }
  int command(i32, i32) { return BadCommand; }
  int stop() { return Ok; }

  static int run(Frame* f) {
    if (!f || f->version != abi) return BadABI;
    f->result = 0;
    if (f->format != format) return f->status = BadFormat;
    Derived instance{};
    static_cast<Module&>(instance).current = f;
    switch (f->op) {
      case Init:    return f->status = instance.init();
      case Process: return f->status = instance.process();
      case Service: return f->status = instance.service();
      case Command: return f->status = instance.command(f->command, f->value);
      case Stop:    return f->status = instance.stop();
      default:      return f->status = BadOp;
    }
  }
};
} // namespace mm

#define MM_EXPORT(Type) \
  extern "C" __attribute__((used, visibility("default"))) int mm_run(::mm::Frame* f) { \
    return ::mm::Module<Type>::run(f); \
  }
#endif
