#include "station.hpp"
#include <algorithm>
#include <emscripten/emscripten.h>
#include <string>
using namespace mm;
namespace {
Library files;
std::unique_ptr<Station> device;
std::string result;
// Per-port one-shot results are a browser convenience. Keep them out of the Pico.
std::array<int, nports> runResult{};
float audio[2048];
int16_t wave[1024];
Station &sys() {
  if (!device) device = std::make_unique<Station>(files);
  return *device;
}
const char *send(std::string s) {
  result = std::move(s);
  return result.c_str();
}
} // namespace
#define API extern "C" EMSCRIPTEN_KEEPALIVE
API void reset(int clear) {
  device.reset();
  runResult.fill(0);
  if (clear) files = Library();
  sys();
}
API int command(int p, const char *s, int kind) {
  auto &d = sys();
  if (unsigned(p) >= nports) return 0;
  if (!kind) {
    d.line(p, s);
    return 1;
  }
  if (kind < 1 || kind > 3) return 0;
  bool accepted = d.exec(p, s, Mode(kind), "editor");
  if (accepted && kind == int(Mode::Run)) runResult[p] = 0;
  return accepted;
}
API int tick(double ms, int turns) {
  auto &d = sys();
  for (int k = 0; k < turns && d.openMask; ++k) {
    unsigned before = d.errors;
    bool once[nports];
    for (int p = 0; p < nports; p++)
      once[p] = d.mode(p) == Mode::Run;
    if (!d.step(uint64_t(ms))) break;
    for (int p = 0; p < nports; p++)
      if (once[p] && !d.jobs[p]) runResult[p] = d.errors == before ? int(d.lastPeak) : -1;
  }
  if (!d.openMask) d.now = std::max(d.now, uint64_t(ms));
  return d.busy();
}
API const char *pull(int p) {
  return send(sys().take(p));
}
API int bytes() {
  return int(result.size());
}
API const char *info(int op) {
  auto &d = sys();
  if (!op) return send(d.status());
  if (op == 1) return send(bindings());
  if (op == 2) return send(d.synth.live.encode());
  if (op == 3) return send(std::string(patches[d.synth.live.patch].name));
  return send("");
}
API double stat(int i) {
  auto &d = sys();
  auto &s = d.synth;
  switch (i) {
  case 0:
    return s.memory.lua;
  case 1:
    return s.memory.peak;
  case 2:
    return s.memory.free();
  case 3:
    return s.active();
  case 4:
    return s.blocks;
  case 5:
    return d.errors;
  case 6:
    return d.completed;
  case 7:
    return s.faults;
  case 8:
    return s.live.gain;
  case 9:
    return s.live.a;
  case 10:
    return s.live.b;
  case 11:
    return s.messages;
  case 12:
    return s.memory.audio;
  case 13:
    return d.lastPeak;
  case 14:
    return s.live.count;
  case 15:
    return s.live.bpm;
  }
  if (i >= 20 && i < 26) return int(d.mode(i - 20));
  if (i >= 30 && i < 36) return d.jobs[i - 30] ? d.jobs[i - 30]->used : 0;
  if (i >= 40 && i < 43) return d.ports[i - 40].binary;
  if (i >= 50 && i < 53) return d.ports[i - 50].dropped;
  if (i >= 60 && i < 66) return d.running(i - 60);
  if (i >= 70 && i < 73) return runResult[i - 70];
  return -1;
}
API void stop(int i) {
  if (i == -1)
    sys().synth.panic();
  else
    sys().stop(i);
}
API void midi(int port, int s, int a, int b) {
  sys().synth.midi(port, s, a, b);
}
API const float *render(int n) {
  for (int k = 0; k < frames * std::clamp(n, 1, 32); k += frames)
    sys().synth.render(audio + k);
  return audio;
}
API const int16_t *waveform() {
  std::copy_n(sys().synth.live.wave, 1024, wave);
  return wave;
}
API const char *list(const char *dir) {
  std::vector<Listing> out;
  std::string s;
  if (files.list(dir, out))
    for (auto &e : out)
      s += e.name + (e.folder ? "/\n" : "\n");
  return send(s);
}
API const char *readFile(const char *path) {
  View v;
  return files.read(path, v) ? send(std::string(v)) : nullptr;
}
API int storeFile(const char *path, const char *data, int n) {
  if (n < 0) return files.remove(path);
  return files.put(path, {data, size_t(n)});
}
API int importImage(const char *data, int n) {
  return n > 0 && sys().restore({data, size_t(n)});
}
API void receive(int p, const char *data, int n) {
  if (n > 0) sys().feed(p, {data, size_t(n)});
}

API int adjust(const char *key, double value) {
  auto &s = sys().synth;
  auto &c = s.live;
  if (View(key) == "bpm") {
    if (!(value >= 1 && value <= 12000)) return 0;
    c.bpm = value;
    return 1;
  }
  if (View(key) == "patch") {
    if (!(value >= 0 && value < std::size(patches))) return 0;
    c.select(patches[int(value)].name);
  } else if (!c.set(key, value))
    return 0;
  return s.prepare();
}
