#include "report.hpp"
#include <emscripten/emscripten.h>
#include <optional>

#define API extern "C" EMSCRIPTEN_KEEPALIVE
using namespace routing;
namespace {
mm::Library files;
mm::Station station(files);
std::optional<Rack> rack;
Recorder recorder;
Bank bank;
std::string sources[2], output;
unsigned authorSlot = 0;
bool author = false;
// Keep the measured Main and Cue samples separate from the slow event monitor.
float pcm[2][2][(limit - first) * period];
void captureText() {
  sources[0] = exportLua(capture(rack->read()));
  sources[1] = exportLua(recorder.take);
}
} // namespace
API const float *channel(unsigned pad, unsigned bus) {
  return pcm[pad & 1][bus & 1];
}
API const int16_t *backing() {
  return bed[0];
}
API int startTake() {
  author = true;
  recorder = {};
  auto &r = rack.emplace(station);
  authorSlot = 0;
  if (!r.begin(0) || !r.render()) return -1;
  captureText();
  return r.read().graph;
}
API int change(int mask) {
  if (!rack || (mask != Link && mask != Main && mask != Bed && mask != Cue) ||
      recorder.take.count >= capacity)
    return -1;
  if (!author) {
    auto &r = rack.emplace(station);
    if (!r.begin(0) || !r.render()) return -1;
    for (unsigned i = 0; i < recorder.take.count; i++) {
      if (r.apply(recorder.take.edits[i]) != Status::Submitted || !r.begin((i + 1) * 4) || !r.render())
        return -1;
    }
    author = true;
  }
  auto value = uint8_t(~rack->read().graph & mask);
  if (!teach(*rack, recorder, {0, uint8_t(mask), value}, ++authorSlot * 4)) return -1;
  captureText();
  return rack->read().graph;
}
API int example() {
  if (startTake() < 0) return 0;
  for (auto edit : audition)
    if (change(edit.mask) < 0) return 0;
  return rack->read().graph;
}
API const char *script(int pad) {
  return sources[pad == 1].c_str();
}
API const char *bindPads(const char *scene, const char *macroText) {
  station.synth.memory.peak = 0;
  Bank candidate;
  if (auto err = compile(station, scene, candidate.pad[0])) return err;
  if (auto err = compile(station, macroText, candidate.pad[1])) return err;
  if (candidate.pad[0].count != 1 || candidate.pad[0].edits[0].mask != All)
    return "Pad 24 needs one scene.";
  auto &plan = candidate.pad[1];
  if (plan.edits[0].mask == All || plan.edits[plan.count - 1].frame > 1024)
    return "Pad 25 needs ordered edits within the first 1,024 frames of this clip.";
  bank = candidate;
  return "";
}
API unsigned heldLua() {
  auto &m = station.synth.memory;
  return m.lua + m.stack + m.contexts;
}
API unsigned peakLua() {
  return station.synth.memory.peak;
}
API const char *runPad(unsigned pad, unsigned index, unsigned fieldMask, unsigned value, unsigned slot,
                       unsigned flags) {
  if (pad > 1 || index > std::size(scenarios) || fieldMask > All || (value & ~fieldMask) || slot < 2192 ||
      slot > 2240)
    return "";
  Scenario custom{"custom",
                  {0, uint8_t(fieldMask), uint8_t(value)},
                  slot,
                  bool(flags & 1),
                  bool(flags & 2),
                  bool(flags & 4),
                  bool(flags & 8),
                  false};
  const auto &test = index == std::size(scenarios) ? custom : scenarios[index];
  // Each performance starts from one shared initial patch. The recording
  // source is retained in text, never in the comparison's mutable graph.
  author = false;
  auto &r = rack.emplace(station);
  Replay replay;
  Report report;
  output = columns;
  for (unsigned i = first; i < limit; ++i) {
    Tick row{i};
    if (!replay.tick(r, bank, pad, test, row)) return "";
    report.sample(r, row);
    for (unsigned sample = 0; sample < period; ++sample) {
      auto at = (i - first) * period + sample;
      pcm[pad][0][at] = r.mainPCM()[sample] / 32768.f;
      pcm[pad][1][at] = r.cuePCM()[sample] / 32768.f;
    }
    char line[320];
    report.row(line, test, pad, row);
    output += '\n';
    output += line;
  }
  return output.c_str();
}
