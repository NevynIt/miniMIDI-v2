// Adapt the Pico's 64-frame USB adapter for an AudioWorklet. Leave the score,
// MIDI replies, controls, voices and stereo output in the firmware code.
#include "engine.hpp"
#include <emscripten/emscripten.h>

namespace engine {
bool receive(uint8_t *packet);
}
using namespace engine;
namespace {
Frame in[frames]{}, out[frames]{};
Midi inbox[maxEvents];
unsigned count = 0;
} // namespace
extern "C" {
EMSCRIPTEN_KEEPALIVE int boot() {
  if (!init())
    return 0;
  reset();
  return 1;
}
EMSCRIPTEN_KEEPALIVE int push(int status, int a, int b) {
  if (count == maxEvents)
    return 0;
  inbox[count++] = {1, uint8_t(status >> 4), uint8_t(status), uint8_t(a),
                    uint8_t(b)};
  return 1;
}
EMSCRIPTEN_KEEPALIVE Frame *render() {
  bool ok = process(in, out, {inbox, count});
  count = 0;
  return ok ? out : nullptr;
}
EMSCRIPTEN_KEEPALIVE int pop() {
  uint8_t p[4];
  return receive(p) ? (p[1] << 16) | (p[2] << 8) | p[3] : 0;
}
}
