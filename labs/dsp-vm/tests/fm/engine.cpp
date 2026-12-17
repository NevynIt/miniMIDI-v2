// Test instrument for the USB kit. One voice per MIDI port, all on the DSP
// core.
#include "engine.hpp"
#include "fm.hpp"
#include <algorithm>
namespace engine {
namespace {
struct Voice {
  fm::Bank bank;
  int note, velocity, amp, brightness;
  bool held;
};
Voice voices[6];
int route, depth;
void event(Midi e) {
  if (e.port < 1 || e.port > 6 || e.data1 > 127 || e.data2 > 127)
    return;
  auto &v = voices[e.port - 1];
  if (e.cin == 11) {
    if (e.data1 == 20 && (e.data2 == 1 || e.data2 == 5 || e.data2 == 32))
      route = e.data2;
    if (e.data1 == 74)
      depth = e.data2;
    if (e.data1 == 123 || e.data1 == 120)
      v = {};
  } else if (e.cin == 9 && e.data2) {
    v = {};
    v.note = e.data1;
    v.velocity = e.data2;
    v.held = true;
    v.brightness = 32767;
    auto s = fm::noteSteps[v.note];
    auto *r = v.bank.r;
    r[fm::op1_step] = s;
    r[fm::op2_step] = s * 2;
    r[fm::op3_step] = s + s / 450;
    r[fm::op4_step] = s * 3;
    r[fm::op5_step] = s * 2 - s / 375;
    r[fm::op6_step] = s * 5;
  } else if ((e.cin == 8 || e.cin == 9) && v.note == e.data1)
    v.held = false;
}
// The patch owns envelopes and timbre. The oscillator call owns phases and
// feedback.
void controls(Voice &v) {
  int target = v.velocity * 26;
  if (v.held)
    v.amp = std::min(v.amp + 500, target);
  else
    v.amp = std::max(0, v.amp - 42);
  v.brightness -= v.brightness >> 8;
  auto *r = v.bank.r;
  int m = (v.brightness * depth) >> 8;
  r[fm::op1_level] = v.amp;
  r[fm::op2_level] = route == 32 ? v.amp >> 2 : m;
  r[fm::op3_level] = v.amp >> 1;
  r[fm::op4_level] = route == 32 ? v.amp >> 3 : m >> 1;
  r[fm::op5_level] = route == 1 ? m >> 2 : v.amp >> 2;
  r[fm::op6_level] = route == 32 ? v.amp >> 3 : m >> 2;
  r[fm::feedback] = 6000;
}
template <int Algorithm> void render(Output out) {
  int mix[frames] = {};
  for (auto &voice : voices) {
    if (!voice.held && !voice.amp)
      continue;
    controls(voice);
    for (int i = 0; i < frames; i++)
      mix[i] += fm::next<Algorithm, FM_BITS, FM_ROUND, FM_PACKED>(voice.bank.r);
  }
  for (int i = 0; i < frames; i++)
    out[i].sample[0] = out[i].sample[1] = fm::clamp(mix[i]);
}
} // namespace
bool init() { return channels == 4 && ports == 6; }
void reset() {
  for (auto &v : voices)
    v = {};
  route = 5;
  depth = 82;
}
bool process(Input in, Output out, Events events) {
  for (auto e : events)
    event(e);
  if (route == 1)
    render<1>(out);
  else if (route == 32)
    render<32>(out);
  else
    render<5>(out);
  for (int i = 0; i < frames; i++) {
    out[i].sample[2] = in[i].sample[2];
    out[i].sample[3] = in[i].sample[3];
  }
  return true;
}
} // namespace engine
