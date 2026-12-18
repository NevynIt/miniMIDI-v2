#pragma once
#include "program.hpp"
#include <memory>
#include <span>

namespace dsp {
enum class Hook { Setup, Attack, Release, Stop, Block, Sample, Count, Post };
enum class Fault { None, Address, Limit, Stack, PC, Numeric, Layout };
const char *reason(Fault);
struct Trace {
  int pc = -1, frame = 0, depth = 0;
  unsigned cost = 0, steps = 0;
  Fault fault = Fault::None;
  Hook hook = Hook::Setup;
};
struct View {
  Sample *data;
  unsigned size;
  bool writable;
};
struct State {
  std::array<Word, Out + 1> r{};
  std::array<uint8_t, 8> indirect{};
  bool fresh = true;
};
// Prepare a validated program off the audio path. One instance per independent run.
class VM {
public:
  explicit VM(Program program, unsigned rate = 48000);
  VM(std::shared_ptr<const Program>, unsigned rate, bool linked = false);
  VM(const VM &) = delete;
  VM &operator=(const VM &) = delete;
  const Program &program() const { return p; }
  unsigned rate() const { return hz; }
  const Trace &trace() const { return t; }
  const State &state() const { return s; }
  View buffer(int index);
  MidiBuffer incoming, outgoing;
  uint32_t actions = 0;
  void (*onAction)(void *, uint32_t) = nullptr;
  void *actionContext = nullptr;
#ifndef DSP_CORE_ONLY
  bool replay = false;
  unsigned stepBase = 0;
  int lastInput = -1;
#endif
  void preserve(const VM &);
  bool control(int reg, double value);
  double mapped(int reg, unsigned position) const;
  double factor(int reg) const;
  bool midi(unsigned cc, unsigned value);
  double value(int reg) const;
  void begin(int frames, Hook event = Hook::Count);
  bool step() { return execute(true); }
  bool running() const { return t.pc >= 0 && t.fault == Fault::None; }
  bool run(int breakpoint = -1);
  // Channel-major host blocks. On runtime failure, dry where available or silence.
  bool process(const float *const *input, float *const *output, int frames,
               Hook event = Hook::Count);
  void fallback();
  std::vector<uint8_t> snapshot() const;
  void snapshot(std::vector<uint8_t> &) const;
  bool restore(std::span<const uint8_t>);

private:
  friend class Rack;
  std::shared_ptr<const Program> owner;
  const Program &p;
  std::array<Sample *, Buffers> external{};
  std::array<Word, RegCount> losses{};
  unsigned slot = 0;
  bool manual = false, finished = false;
public:
  void reset();
  void connect(unsigned bus, Sample* notes, unsigned cell) { external[bus] = notes; slot = cell; }
  bool accelerated() const { return chain.count != 0; }
private:
  void refresh(int);
  void invoke(Hook, int frame);
  void prepare(int n);
  void startPrepared(Hook event);
  int post = -1;
  bool valid = false;
  unsigned hz;
  State s, initial;
  bool cached = false;
  std::array<std::vector<Sample>, Buffers + Channels * 2> mem;
  std::array<int, int(Hook::Count)> hooks{};
  std::array<int, 16> stack{};
  std::array<const Native *, 16> kernels{};
#if DSP_FIXED && DSP_NATIVE_CHAIN
  // Only for a straight-line sample hook with private state and a single WRITE.
  struct Call {
    Sample (*run)(Sample, Word *);
    Word *base;
  };
  struct Chain {
    Call calls[4];
    unsigned count = 0, cost = 0;
    Sample *output = nullptr;
  } chain{};
  void resolveChain();
#endif
  int frames = 0;
  Hook event = Hook::Count;
  Trace t;
  bool execute(bool single);
  void schedule();
  void fail(Fault e) { t.fault = e; }
  bool charge(unsigned n);
};
} // namespace dsp
