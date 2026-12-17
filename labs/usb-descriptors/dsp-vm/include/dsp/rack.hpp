#pragma once
#include "vm.hpp"
#include <vector>

namespace dsp {
// One ordered machine. Prepare a replacement and load all selected packages off the audio path.
struct Event {
  enum Type { On, Off, CC, Disconnect, Control, Trigger, Panic };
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
  bool oldest = true, continuous = false;
  std::vector<Voice> voices;
  std::vector<Held> held;
  std::vector<int> pedals;
};
// Shared with the fixed Keys renderer. Same note, pedal, steal and panic rules.
template <class Publish>
void allocate(Instrument &inst, uint64_t &clock, const Event &e, Publish publish) {
  if (e.type != Event::Panic && ((inst.source && e.source && inst.source != e.source) ||
                                 (inst.channel && e.channel && inst.channel != e.channel)))
    return;
  auto &voices = inst.voices;
  const int n = voices.size(), route = e.source * 32 + e.channel;
  auto &held = inst.held;
  auto &pedals = inst.pedals;
  auto pedal = std::find(pedals.begin(), pedals.end(), route);
  auto release = [&](int v) {
    auto &a = voices[v];
    a.mode = Voice::Tail;
    a.age = ++clock;
    publish(v, Hook::Release);
  };
  if (e.type == Event::On && e.b > 0 && held.size() < 128) {
    int free = -1, tail = -1, old = -1;
    for (int v = 0; v < n; v++) {
      auto &a = voices[v];
      if (!a.mode) {
        free = v;
        break;
      }
      if (a.mode == Voice::Tail && (tail < 0 || a.age < voices[tail].age))
        tail = v;
      if (old < 0 || a.age < voices[old].age)
        old = v;
    }
    int v = free >= 0 ? free : tail >= 0 ? tail : inst.oldest ? old : -1;
    uint64_t id = ++clock;
    held.push_back({e.source, e.channel, e.a, id});
    if (v < 0)
      return;
    voices[v] = {Voice::Key, e.a, e.b, e.source, e.channel, id, id};
    publish(v, Hook::Attack);
  } else if (e.type == Event::Off || (e.type == Event::On && !e.b)) {
    auto match = std::find_if(held.begin(), held.end(), [&](const Held &h) {
      return h.key == e.a && h.source == e.source && h.channel == e.channel;
    });
    if (match == held.end())
      return;
    for (int v = 0; v < n; v++)
      if (voices[v].id == match->id && voices[v].mode == Voice::Key) {
        if (pedal != pedals.end())
          voices[v].mode = Voice::Pedal;
        else
          release(v);
      }
    held.erase(match);
  } else if (e.type == Event::CC && e.a == 64) {
    if (e.b >= 64) {
      if (pedal == pedals.end() && pedals.size() < 32)
        pedals.push_back(route);
    } else if (pedal != pedals.end()) {
      pedals.erase(pedal);
      for (int v = 0; v < n; v++)
        if (voices[v].mode == Voice::Pedal && voices[v].source == e.source &&
            voices[v].channel == e.channel)
          release(v);
    }
  } else {
    // Panic, disconnect or an exhausted key ledger. A missing Note Off must not hang audio.
    auto matches = [&](int src, int ch) {
      return e.type == Event::Panic || e.type == Event::On ||
             ((!e.source || e.source == src) && (!e.channel || e.channel == ch));
    };
    std::erase_if(held, [&](auto &h) { return matches(h.source, h.channel); });
    std::erase_if(pedals, [&](int p) { return matches(p / 32, p % 32); });
    for (int v = 0; v < n; v++) {
      auto &a = voices[v];
      if (!a.mode || !matches(a.source, a.channel))
        continue;
      if (e.type == Event::CC && e.a == 123) {
        release(v);
        continue;
      }
      a.mode = Voice::Idle;
      publish(v, Hook::Stop);
    }
  }
}
struct Part {
  std::string name;
  int group = -1, voice = 0, definition = 0;
  bool mix = true, disabled = false, asleep = false, started = false;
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
  bool begin(int n, const float *const *input, std::span<const Event> events = {});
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
  int destinations(Write (&spans)[5]) const;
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
  enum Phase { Setup, Events, Hooks, Blocks, Samples, After, End } phase = End;
  bool parse(std::string_view, std::span<const uint8_t>, bool);
  bool bind(int, unsigned, bool);
  void schedule();
  void apply(const Event &);
  void publish(int, int, Hook);
  void fault(Part &);
};
} // namespace dsp
