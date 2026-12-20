#pragma once
#include "dsp/rack.hpp"
#include "fx.hpp"
#include "transfer.hpp"
#include <atomic>

// One publisher for Studio's six-voice A bank and custom insert X.
namespace r18 {
using E = dsp::Event;
using Sample = dsp::Sample;
constexpr unsigned N = 64, Voices = 6, Fade = 256, TailBlocks = 64;
constexpr unsigned Synth = 1, Effect = 2, Both = 3;
enum Policy : unsigned { Future, Transfer, Blend, Cold };
enum class State : unsigned { Idle, Ready, Queued, Busy };
struct Edit {
  unsigned mask = 0;
  bool compatible = true;
  uint32_t ids[2]{};
  std::unique_ptr<dsp::Rack> shadow;
  studio::Fx wet;
  uint64_t parameters = 0;
};
struct Output {
  Sample dry[N]{}, wet[N]{};
};
struct Meter {
  unsigned requests = 0, applied = 0, skipped = 0, rolledBack = 0;
  unsigned inherited = 0, fxOwners = 0, rendering = 0, oldFx = 0;
  uint64_t committedAt = 0;
};
class Live {
public:
  Live(dsp::Rack &a, studio::Fx &x, uint32_t synth, uint32_t effect);
  ~Live();
  Live(const Live &) = delete;
  // Control side, serialized. Little-endian DVM images arrive via Studio Transfer.
  const char *stage(unsigned mask, const band::Transfer *a, const band::Transfer *x);
  const char *arm(uint64_t frame, Policy how, bool rollback = false);
  bool discard();
  State state() const { return flag.load(std::memory_order_acquire); }
  bool compatible() const { return next && next->compatible; }
  unsigned staged() const { return next && state() == State::Ready ? next->mask : 0; }
  bool canUndo() const { return undo && previous; }
  // Audio side. Absolute frame of this 64-frame block, before any MIDI.
  bool process(uint64_t frame, std::span<const E> events, Output &out, const Sample *send = nullptr);
  void jumped();
  Meter meter{};
  uint32_t ids[2];
  uint64_t boundary = 0;

private:
  dsp::Rack &rack;
  studio::Fx &fx;
  std::unique_ptr<Edit> next, previous;
  std::atomic<State> flag{State::Idle};
  Policy policy = Transfer;
  bool reverting = false, undo = false;
  unsigned fade = 0, tail = 0;
  uint8_t prior = 0, oldSend = 0;
  void publish(uint64_t frame);
  void exchange(int voice);
  static void attack(void *, dsp::Part &);
};
bool emptyBank(dsp::Rack &rack);
bool bind(dsp::Rack &rack, studio::Fx &fx, const band::Transfer &data, uint32_t &id);
} // namespace r18
