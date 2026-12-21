#include "author.hpp"
#include "fixture.hpp"
#include <emscripten/emscripten.h>
#include <new>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
namespace {
demo::Band local;
author::Phrase draft;
int16_t audio[96 * 50];
} // namespace
API void resetBand() {
  local.~Band();
  new (&local) demo::Band();
}
API const char *exchange(const char *line) {
  return local.input(line);
}
API void connected(int on) {
  local.connect(on);
}
API void grants(int mask) {
  local.grant = mask;
}
API void panicBand() {
  local.panic();
}
API uint32_t meter(int i) {
  switch (i) {
  case 0:
    return local.block;
  case 1:
    return local.attacks;
  case 2:
    return local.releases;
  case 3:
    return local.first;
  case 4:
    return local.key;
  case 5:
    return local.hash;
  case 6:
    return local.music.drops;
  case 7:
    return local.music.seq.voices();
  default:
    return 0;
  }
}
API int16_t *advance(int n) {
  if (n < 0 || n > 50) return nullptr;
  for (int k = 0; k < n; ++k) {
    local.tick();
    std::memcpy(audio + k * 96, local.pcm, 192);
  }
  return audio;
}
API const char *compilePhrase(const char *source) {
  draft.compile(source);
  return draft.error;
}
API const uint8_t *notes() {
  return draft.bytes;
}
API unsigned cost(int how) {
  return how ? draft.peak : draft.live;
}
