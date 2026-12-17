#pragma once
#include "vm.hpp"
#include <vector>

namespace dsp {
// One ordered machine. Prepare a replacement and load all selected packages off the audio path.
struct Event {
  enum Type { On, Off, CC, Disconnect, Control, Trigger, Panic, Raw };
  int frame = 0, type = On, source = 1, channel = 1, a = 0, b = 0;
  double value = 0;
};
struct Voice {
  enum Mode { Idle, Key, Pedal, Tail };
  int mode = Idle, key = -1, velocity = 0, source = 0, channel = 0;
  uint64_t id = 0, age = 0;
};
struct Held {
  int source, channel, key;
  uint64_t id;
};
struct Instrument {
  std::string name;
  int bus = 0, base = 0, channel = 0, source = 0;
  bool oldest = true, continuous = false, routed = false;
  std::vector<Voice> voices;
  std::vector<Held> held;
  std::vector<int> pedals;
};
struct Part {
  std::string name;
  int group = -1, voice = 0, definition = 0;
  bool mix = true, disabled = false, asleep = false, started = false;
  bool staged = false;
  unsigned connected = 0;
  Hook pending = Hook::Count;
  std::unique_ptr<VM> vm;
};
class Rack {
public:
  explicit Rack(unsigned rate = 48000) : hz(std::clamp(rate, 8000u, 384000u)) {}
  // On failure discard this candidate. No mutations to a playing rack are required.
  bool add(std::string_view source);
  bool loadPackage(std::span<const uint8_t> package);
  std::vector<uint8_t> package() const;
  std::string manifest() const;
  std::string error;
  std::vector<Part> parts;
  std::vector<Instrument> instruments;
  std::array<std::vector<Sample>, Buffers> shared;
  std::array<bool, Buffers> streaming{};
  std::array<int, Channels> inputBus{-1, -1, -1, -1, -1, -1, -1, -1}, outputBus = inputBus;
  unsigned hz;
  static constexpr int MaxEvents = 128, MaxParts = 64;
  int current = -1, frame = 0, frames = 0;
  unsigned steps = 0;
  int eventIndex = 0;
  void reset();
  bool begin(int n, const float *const *input, std::span<const Event> events = {},
             const Sample *const *nativeInput = nullptr);
  bool step(bool debug = false);
  bool run(bool debug = false);
  bool active() const { return current >= 0; }
  float output(int ch, int index) const;
  bool audible(int part) const;
  // Host data is restored only at block boundaries. Resume a partial block by replaying its prefix.
#ifndef DSP_CORE_ONLY
  void snapshot(std::vector<uint8_t> &) const;
  bool restore(std::span<const uint8_t>);
  bool edit(int part, int buffer, int at, double value, bool raw = false);
  struct Write {
    int part = -1, buffer = -1, first = 0, count = 0;
  };
  int destinations(Write (&spans)[9]) const;
  void (*onExternal)(void *, Write, int, bool) = nullptr;
  void *context = nullptr;
#endif
private:
#ifndef DSP_CORE_ONLY
  friend class Debugger;
  bool transfer(std::vector<uint8_t> *, std::span<const uint8_t>);
  int until = -1;
#endif
  std::string layout;
  unsigned definitions = 0;
  size_t allocation = 0;
  uint64_t clock = 0;
  std::array<Event, MaxEvents> events;
  int count = 0, scan = 0;
  enum Phase { Sources, Setup, Events, Hooks, Blocks, Samples, After, End } phase = End;
  template<bool binary> bool parse(std::string_view, std::span<const uint8_t>);
  bool bind(int, unsigned, bool);
  void schedule(bool live = false);
#if DSP_FIXED && DSP_NATIVE_CHAIN
  bool runChains();
#endif
  struct Route {
    int from, port, to, input;
  }; // input 0 selects a rack instrument
  struct Delivery {
    int group;
    Message message;
#ifndef DSP_CORE_ONLY
    int from = -1;
    unsigned record = 0;
#endif
  };
  std::vector<Route> routes;
  std::vector<Delivery> batch;
  unsigned delivery = 0;
  int producer = -1;
  void handoff(int);
  void apply(const Event &, int group = -1, int voice = 0);
  void publish(int, int, Hook);
  void fault(Part &);
};
} // namespace dsp
