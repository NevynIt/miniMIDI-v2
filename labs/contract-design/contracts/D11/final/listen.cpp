#include "support.hpp"
using namespace countin;
extern "C" void tone(unsigned *, unsigned, const std::int16_t *,
                     std::int16_t *);
extern "C" void sum_pair(const std::int16_t *, const std::int16_t *,
                         std::int16_t *);
extern "C" unsigned tactile(unsigned);

namespace {
Build actual{}, reference{};
float audio[96000];
unsigned accents[4];
constexpr Project choices[] = {{Board::expanded, 2, 24, 104, false, false},
                               {Board::expanded, 2, 24, 136, false, true},
                               {Board::expanded, 2, 24, 104, false, true},
                               {Board::compact, 2, 24, 104, false, false}};
} // namespace
// The embedding host supplies both identities outside the editable choices.
extern "C" unsigned char *digest(unsigned proof) {
  return proof ? reference.image : actual.image;
}
extern "C" unsigned accent(unsigned beat) {
  return beat < 4 ? accents[beat] : 0;
}
extern "C" unsigned diagnose(unsigned mode) {
  if (mode >= 4)
    return 3;
#ifdef __EMSCRIPTEN__
  constexpr Word first = 201;
#else
  constexpr Word first = 101;
#endif
  actual.profile = first + mode;
  // Only two fixed selections have offline records.
  reference.profile = mode < 2 ? first + mode : 0;
  auto report = inspect(choices[mode], actual, {reference, Grade::replay});
  if (report.issue == Issue::lead)
    return 1;
  if (report.issue == Issue::overlap)
    return 2;
  return report.issue == Issue::none && report.grade == Grade::replay ? 0 : 3;
}
extern "C" float *render(unsigned mode) {
  if (diagnose(mode))
    return nullptr;
  std::int16_t wave[32]{}, left[32], right[32], mix[32];
  for (int i = 0; i < 32; ++i)
    wave[i] = 800 * (i < 8 ? i : i < 24 ? 16 - i : i - 32);
  unsigned a = 0, b = 0;
  constexpr unsigned step[] = {40, 50, 60, 50};
  for (unsigned beat = 0; beat < 4; ++beat) {
    // Sonify the second actuator two beats out of phase.
    int strength = tactile(beat);
    if (choices[mode].secondCue && tactile(beat + 2) == 2)
      strength = 2;
    accents[beat] = strength;
    for (unsigned block = 0; block < 750; ++block) {
      tone(&a, step[beat], wave, left);
      tone(&b, step[beat] * 2, wave, right);
      sum_pair(left, right, mix);
      for (unsigned i = 0; i < 32; ++i) {
        unsigned f = 32 * block + i;
        float attack = f < 192 ? f / 192.f : 1.f;
        float fade = (23999 - f) / 24000.f;
        audio[beat * 24000 + f] =
            mix[i] * strength * (attack * fade * fade / 32768.f);
      }
    }
  }
  return audio;
}
