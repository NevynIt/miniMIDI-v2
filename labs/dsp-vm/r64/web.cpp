#include "reference.hpp"
#include <emscripten/emscripten.h>

namespace {
ref::Sample buffer[ref::MaxFrames];
ref::Result result;
int frames, gate;
} // namespace

extern "C" {
EMSCRIPTEN_KEEPALIVE const ref::Sample *render(int path, int scene,
                                               int velocity, int key) {
  if (unsigned(path) >= ref::Paths || unsigned(scene) >= ref::Count ||
      velocity < 1 || velocity > 127 || unsigned(key) > 127)
    return nullptr;
  ref::Score score(scene, velocity, key);
  frames = score.length;
  gate = score.release;
  ref::run(path, [&](auto synth) {
    result = ref::take(synth, score, 32, buffer, [](bool) {});
  });
  return buffer;
}
EMSCRIPTEN_KEEPALIVE uint32_t statAt(int slot) {
  switch (slot) {
  case 0:
    return frames;
  case 1:
    return result.hash;
  case 2:
    return result.voices;
  case 3:
    return result.peak;
  case 4:
    return result.clipped;
  case 5:
    return gate;
  default:
    return 0;
  }
}
}
