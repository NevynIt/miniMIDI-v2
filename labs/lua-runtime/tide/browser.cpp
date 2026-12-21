// Same 64-frame blocks, clock, score and Fixed16 instruments as render.cpp.
// No hardware APIs are linked into this build.
#include "duet.hpp"
#include "engine.hpp"
#include "station.hpp"
#include <emscripten/emscripten.h>
#include <string>
#include <vector>

#define API extern "C" EMSCRIPTEN_KEEPALIVE
namespace {
mm::Library files(2048);
mm::Station station(files);
std::vector<engine::Midi> events;
std::string logText;
float stereo[2][1024];
uint64_t block;
void emit(int port, int status, int key, int value) {
  events.push_back({uint8_t(port), uint8_t(status >> 4), uint8_t(status), uint8_t(key), uint8_t(value)});
}
} // namespace

API int initTide() {
  station.synth.notify = emit;
  station.synth.memory.capacity = 40 * 1024;
  station.limits.slice = 96;
  station.limits.perState = 36 * 1024;
  if (!engine::init()) return 0;
  engine::reset();
  return 1;
}
API void sendLine(const char *text) {
  if (mm::View(text) == "quiet") {
    station.stop(0);
    events.clear();
    engine::reset();
    return;
  }
  station.line(0, text);
}
API const char *replies() {
  logText = station.take(0);
  return logText.c_str();
}
API unsigned panel() {
  return duet::panel();
}
API unsigned luaHeap() {
  return station.synth.memory.lua;
}
API const float *renderTide() {
  engine::Frame silence[64]{}, audio[64];
  for (int n = 0; n < 1024; n += 64) {
    station.step(block++ * 4 / 3);
    const bool ok = events.size() <= engine::maxEvents && engine::process(silence, audio, events);
    events.clear();
    if (!ok) {
      station.stop(0);
      engine::reset();
      return nullptr;
    }
    for (unsigned i = 0; i < 64; ++i)
      for (unsigned c = 0; c < 2; ++c)
        stereo[c][n + i] = audio[i].sample[c] / 32768.f;
  }
  return stereo[0];
}
