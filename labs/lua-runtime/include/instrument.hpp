#pragma once
#include "storage.hpp"
#include <array>
#include <cstdint>
#include <cstdlib>
#include <memory>

namespace mm {
constexpr int rate = 48000, frames = 64, waveLength = 1024, voices = 8;
struct Budget {
  size_t capacity = 288 * 1024, lua = 0, peak = 0, audio = 0, stack = 0, contexts = 0;
  size_t free() const { return capacity - lua - audio - stack - contexts; }
};
struct Param {
  View name;
  float low, high, initial;
  int cc;
};
struct Patch {
  View name;
  Param a, b;
};
inline constexpr Patch patches[] = {
    {"dry", {}, {}},
#if MM_DSP
    {"lowpass", {"cutoff", 200, 9600, 1250, 74}, {"resonance", 0, 1, .707f, 71}},
    {"drive", {"amount", 0, 1, .78f, 74}, {}},
    {"ring", {"carrier", 20, 640, 86, 74}, {}},
    {"echo", {"feedback", 0, 1, .62f, 74}, {"blend", 0, 1, .6f, 1}},
#endif
};
struct Tone {
  int16_t wave[waveLength];
  float tuning[128], gain = .4f, feedback = 0, bpm = 108;
  uint8_t velocity[128], pattern[32]{}, count = 0, cable = 0, patch = 0;
  int transpose = 0;
  float a = 0, b = 0;
};
struct Settings : Tone {
  std::map<std::string, std::string, std::less<>> records;
  Settings();
  bool select(View name);
  float *parameter(View name);
  bool valid() const;
  bool set(View name, float value);
  bool record(View name, View bytes);
  std::string encode() const;
  bool decode(View bytes);
};
struct Effects;
class Instrument {
  struct Voice {
    uint32_t phase = 0, step = 0;
    uint8_t key = 0;
    bool pattern = false;
    int amp = 0;
  };
  Voice bank[voices]{};
  unsigned next = 0, step = 0, remaining = 0;
  int last = -1;
  int16_t *delay = nullptr;
  size_t length = 0, cursor = 0;
  std::unique_ptr<Effects> fx;
  void key(int note, int velocity, bool pattern = false);

public:
#if MM_R86
  // Borrow the single input owner. This also catches MIDI all-notes-off.
  struct Controls {
    virtual void stopped(bool) = 0;
  };
  Controls *controls = nullptr;
#endif
  void (*notify)(int port, int status, int key, int value) = nullptr;
  Budget memory;
  Settings live;
  uint64_t blocks = 0, messages = 0;
  uint32_t faults = 0;
  std::array<unsigned char, 4> lastMidi{};
  explicit Instrument();
  ~Instrument();
  unsigned active() const;
  void panic();
  void note(int note, int velocity);
  void midi(int cable, int status, int data1, int data2);
  bool reserveDelay(size_t samples);
  bool prepare();
  void render(float *mono);
};
} // namespace mm
