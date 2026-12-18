#include "duet.hpp"
#include "engine.hpp"
#include "station.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <vector>
static std::vector<engine::Midi> events;
static int notes[3][128], starts, ends, controls, patches;
static void emit(int port, int s, int a, int b) {
  events.push_back({uint8_t(port), uint8_t(s >> 4), uint8_t(s), uint8_t(a), uint8_t(b)});
  if (s == 144) {
    ++notes[port][a];
    ++starts;
  }
  if (s == 128) {
    --notes[port][a];
    ++ends;
  }
  controls += s == 176;
  patches += s == 192;
}
int main(int argc, char **argv) {
  mm::Library files(2048);
  mm::Station station(files);
  station.synth.notify = emit;
  station.synth.memory.capacity = 40 * 1024;
  station.limits.slice = 96;
  station.limits.perState = 36 * 1024;
  if (!engine::init()) return 2;
  engine::reset();
  station.line(0, argc > 1 ? argv[1] : "run /flash/show.lua");
  std::ofstream out("build-tide/tide.raw", std::ios::binary);
  engine::Frame silence[64]{}, audio[64];
  long long energy[2]{};
  for (int i = 0; i < 9000; ++i) {
    station.step(i * 4 / 3);
    if (events.size() > 8 || !engine::process(silence, audio, events)) return 3;
    events.clear();
    for (auto &frame : audio)
      for (int c = 0; c < 2; ++c)
        energy[c] += int(frame.sample[c]) * frame.sample[c];
    out.write((char *)audio, sizeof audio);
  }
  std::cout << station.take(0) << "peak " << station.lastPeak << " remaining " << station.synth.memory.lua
            << " notes " << starts << "/" << ends << " CC " << controls << " programs " << patches
            << " energy " << energy[0] << " " << energy[1] << "\n";
  for (auto &port : notes)
    for (int n : port)
      if (n) return 4;
  if (station.openMask || station.errors || station.synth.memory.lua || !out) return 5;
  if (argc == 1 &&
      (starts != 80 || ends != 80 || controls != 64 || patches != 8 || !energy[0] || !energy[1]))
    return 6;
}
