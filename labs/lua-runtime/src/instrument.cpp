#include "instrument.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#if MM_DSP
#include "dsp/vm.hpp"
#endif
namespace mm {
Settings::Settings() {
  for (int i = 0; i < waveLength; ++i)
    wave[i] = int16_t(std::sin(i * (6.283185307179586 / waveLength)) * 30000);
  for (int i = 0; i < 128; ++i) {
    velocity[i] = i;
    tuning[i] = 440.0 * std::exp2((i - 69) / 12.0);
  }
}
bool Settings::select(View name) {
  for (size_t i = 0; i < std::size(patches); i++)
    if (name == patches[i].name) {
      patch = i;
      a = patches[i].a.initial;
      b = patches[i].b.initial;
      return true;
    }
  return false;
}
float *Settings::parameter(View name) {
  if (name.empty()) return nullptr;
  if (name == "gain") return &gain;
  if (name == "delay_feedback") return &feedback;
  if (name == patches[patch].a.name) return &a;
  if (name == patches[patch].b.name) return &b;
  return nullptr;
}
static bool range(float v, float lo, float hi) {
  return v >= lo && v <= hi;
}
bool Settings::set(View name, float value) {
  auto p = parameter(name);
  if (!p || !range(value, -32768, 32768)) return false;
  if (p == &a || p == &b) {
    auto f = p == &a ? patches[patch].a : patches[patch].b;
    if (!range(value, f.low, f.high)) return false;
  }
  *p = value;
  return true;
}
bool Settings::valid() const {
  if (patch >= std::size(patches) || count > 32 || cable > 16 || transpose < -127 || transpose > 127 ||
      !range(gain, -32768, 32768) || !range(feedback, -32768, 32768) || !range(bpm, 1, 12000))
    return false;
  const auto &p = patches[patch];
  if (!range(a, p.a.low, p.a.high) || !range(b, p.b.low, p.b.high)) return false;
  for (unsigned i = 0; i < 128; i++)
    if (!range(tuning[i], 0, 192000) || velocity[i] > 127) return false;
  for (auto n : pattern)
    if (n > 127 && n != 255) return false;
  return true;
}
bool Settings::record(View key, View bytes) {
  if (key.empty() || key.size() > 63 || bytes.size() > 8192) return false;
  size_t total = bytes.size();
  for (auto &[k, v] : records)
    if (k != key) total += v.size();
  if (total > 8192 || (records.size() == 16 && !records.contains(key))) return false;
  records[std::string(key)] = std::string(bytes);
  return true;
}
// Canonical settings image. No C++ layouts, borrowed addresses or interpreter state.
static uint32_t crc(View s) {
  uint32_t c = ~0u;
  for (unsigned char b : s) {
    c ^= b;
    for (int i = 0; i < 8; i++)
      c = (c >> 1) ^ ((0 - (c & 1)) & 0xedb88320u);
  }
  return ~c;
}
std::string Settings::encode() const {
  std::string s = "MML1";
  auto word = [&](uint32_t x, int n = 4) {
    for (int i = 0; i < n; ++i)
      s += char(x >> (8 * i));
  };
  for (auto x : wave)
    word(uint16_t(x), 2);
  for (auto x : tuning)
    word(std::bit_cast<uint32_t>(x));
  for (float x : {gain, feedback, bpm, a, b})
    word(std::bit_cast<uint32_t>(x));
  s.append((const char *)velocity, 128);
  s.append((const char *)pattern, 32);
  for (int v : {int(count), int(cable), int(patch), transpose + 127, int(records.size())})
    s += char(v);
  for (auto &[k, v] : records) {
    s += char(k.size());
    word(v.size(), 2);
    s += k;
    s += v;
  }
  word(crc(s));
  return s;
}
bool Settings::decode(View s) {
  if (s.size() < 2753 || s.size() > 13000 || s.substr(0, 4) != "MML1") return false;
  auto sum = crc(s.substr(0, s.size() - 4));
  s.remove_prefix(4);
  auto word = [&](int n = 4) {
    uint32_t x = 0;
    for (int i = 0; i < n; i++)
      x |= uint32_t((uint8_t)s[i]) << (8 * i);
    s.remove_prefix(n);
    return x;
  };
  // Fixed payload = 2,048 + 512 + 20 + 160 + 5. At least four CRC bytes follow.
  for (auto &x : wave)
    x = int16_t(word(2));
  for (auto &x : tuning)
    x = std::bit_cast<float>(word());
  for (auto p : {&gain, &feedback, &bpm, &a, &b})
    *p = std::bit_cast<float>(word());
  for (auto &x : velocity)
    x = word(1);
  for (auto &x : pattern)
    x = word(1);
  count = word(1);
  cable = word(1);
  patch = word(1);
  transpose = int(word(1)) - 127;
  auto n = word(1);
  records.clear();
  for (unsigned i = 0; i < n; i++) {
    if (s.size() < 7) return false;
    auto k = word(1), v = word(2);
    if (k + v + 4 > s.size() || records.contains(s.substr(0, k)) ||
        !record(s.substr(0, k), s.substr(k, v)))
      return false;
    s.remove_prefix(k + v);
  }
  return s.size() == 4 && sum == word() && valid();
}
struct Effects {
#if MM_DSP
  std::unique_ptr<dsp::VM> vm;
  int selected = -1;
  float a = 0, b = 0;
  bool prepare(const Settings &cfg) {
    if (selected != cfg.patch) {
      vm.reset();
      selected = cfg.patch;
      if (selected) {
        auto code = dsp::assemble(asset(std::string(patches[selected].name) + ".dsp"));
        if (!code) return false;
        vm = std::make_unique<dsp::VM>(std::move(code.program), rate);
        a = cfg.a + 1;
        b = cfg.b + 1;
      }
    }
    if (!vm) return selected == 0;
    if (a != cfg.a) {
      a = cfg.a;
      if (!vm->control(12, a)) return false;
    }
    if (b != cfg.b) {
      b = cfg.b;
      if (!patches[selected].b.name.empty() && !vm->control(13, b)) return false;
    }
    return true;
  }
  void silence() {
    if (!vm) return;
    vm->reset();
    // Reset the VM's delay and filter history while keeping the performer's controls.
    vm->control(12, a);
    if (!patches[selected].b.name.empty()) vm->control(13, b);
  }
  bool apply(float *samples) {
    if (!vm) return true;
    const float *in[2] = {samples, samples};
    float right[frames];
    float *out[2] = {samples, right};
    return vm->process(in, out, frames);
  }
#else
  void silence() {}
  bool prepare(const Settings &) {
    return true;
  }
  bool apply(float *) {
    return true;
  }
#endif
};
Instrument::Instrument() : fx(std::make_unique<Effects>()) {}
Instrument::~Instrument() {
  std::free(delay);
}
bool Instrument::reserveDelay(size_t n) {
  if (n > (memory.free() + memory.audio) / sizeof(int16_t)) return false;
  if (n) {
    auto p = std::realloc(delay, n * sizeof(int16_t));
    if (!p) return false;
    delay = (int16_t *)p;
    std::memset(p, 0, n * sizeof(int16_t));
  } else {
    std::free(delay);
    delay = nullptr;
  }
  memory.audio = n * sizeof(int16_t);
  length = n;
  cursor = 0;
  return true;
}
unsigned Instrument::active() const {
  unsigned n = 0;
  for (auto &v : bank)
    if (v.amp) n++;
  return n;
}
void Instrument::panic() {
#if MM_R86
  if (controls) controls->stopped(true);
#endif
  if (notify) notify(0, 0xb0, 120, 0);
  for (auto &v : bank)
    v = {};
  live.count = 0;
  last = -1;
  remaining = step = 0;
  if (delay) std::memset(delay, 0, memory.audio);
  fx->silence();
}
void Instrument::key(int note, int velocity, bool pattern) {
  if (!velocity) {
    for (auto &v : bank)
      if (v.key == note && v.pattern == pattern) v.amp = 0;
    return;
  }
  int k = std::clamp(note + live.transpose, 0, 127);
  unsigned i = 0;
  while (i < voices && bank[i].amp)
    i++;
  if (i == voices) i = next++ % voices;
  auto delta = uint64_t(live.tuning[k] * (4294967296.0 / rate));
  bank[i] = {0, uint32_t(delta), uint8_t(note), pattern, live.velocity[velocity]};
}
void Instrument::note(int n, int v) {
  if (n >= 0 && n <= 127 && v >= 0 && v <= 127) {
    if (notify) notify(0, 144, n, v);
    key(n, v);
  }
}
void Instrument::midi(int port, int s, int a, int b) {
  lastMidi = {uint8_t(port), uint8_t(s), uint8_t(a), uint8_t(b)};
  messages++;
  if ((live.cable && live.cable != port) || unsigned(a) > 127 || unsigned(b) > 127) return;
  if (notify) notify(port, s, a, b);
  switch (s & 240) {
  case 0x80:
    key(a, 0);
    break;
  case 0x90:
    key(a, b);
    break;
  case 0xb0: {
    if (a == 120 || a == 123) {
      panic();
      break;
    }
    auto &p = patches[live.patch];
    for (auto &f : {p.a, p.b})
      if (f.cc == a && !f.name.empty()) {
        float u = b / 127.f;
        live.set(f.name, f.name == "cutoff" || f.name == "carrier" ? f.low * std::pow(f.high / f.low, u)
                                                                   : f.low + (f.high - f.low) * u);
        prepare(); // Incoming controllers work after the last Lua job has exited.
      }
  }
  }
}
bool Instrument::prepare() {
  if (fx->prepare(live)) return true;
  ++faults;
  return false;
}
void Instrument::render(float *out) {
  ++blocks;
  for (int i = 0; i < frames; i++) {
    if (live.count && remaining == 0) {
      if (last >= 0) key(last, 0, true);
      last = live.pattern[step++ % live.count];
      if (last < 128)
        key(last, 96, true);
      else
        last = -1;
      remaining = unsigned(rate * 15 / live.bpm);
    }
    if (remaining && !--remaining && last >= 0) {
      key(last, 0, true);
      last = -1;
    }
    int total = 0;
    for (auto &v : bank)
      if (v.amp) {
        total += int(live.wave[v.phase >> 22]) * v.amp;
        v.phase += v.step;
      }
    float y = (total / (32768.f * 127.f)) * live.gain;
    if (length) {
      y += delay[cursor] / 32768.f * live.feedback;
      delay[cursor] = int16_t(std::clamp(y, -1.f, 1.f) * 32767);
      if (++cursor == length) cursor = 0;
    }
    out[i] = std::clamp(y, -1.f, 1.f);
  }
  if (!fx->apply(out)) faults++;
}
} // namespace mm
