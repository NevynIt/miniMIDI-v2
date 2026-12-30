#include "song.hpp"

namespace song {
// R247 pitch.inc, one octave either side of middle C, Q16 playback step.
static constexpr i32 pitch[] = {
  32768, 34716, 36781, 38968, 41285, 43740, 46341, 49097, 52016, 55109,
  58386, 61858, 65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193,
  104032, 110218, 116772, 123715, 131072
};
static_assert(sizeof(pitch) / sizeof(*pitch) == highestKey - lowestKey + 1);

static void apply(i32* s, i32 message) {
  i32 status = message >> 16, key = (message >> 8) & 127, value = message & 127;
  if (status == 0xb0) {
    s[Volume] = value;
  } else if (status == 0x90 && value) {
    s[Key] = key;
    s[Velocity] = value;
    s[Phase] = 0;
    s[Step] = pitch[key - lowestKey];
  } else if (key == s[Key]) {
    s[Velocity] = 0;  // A late off for a replaced note leaves this voice alone.
  }
}

// R230 linear230. Round ties upwards, avoiding signed overflow at both rails.
static i32 interpolate(i32 a, i32 b, u32 fraction) {
  if (a <= b) return a + i32((u32(b - a) * fraction + 32768) >> 16);
  return a - i32((u32(a - b) * fraction + 32767) >> 16);
}

static i32 scale(i32 midi) { return midi == 127 ? 128 : midi; }

void render(i32* s, const Batch& batch, mm::AudioWindow output) {
  i32 next = 0;
  const i32 end = s[SampleCount] << 16;
  for (i32 i = 0; i < i32(mm::frames); ++i) {
    while (next < batch.count && batch.events[next].offset == i)
      apply(s, batch.events[next++].message);
    if (!s[Velocity]) {
      output[i] = mm::Sample{};
      continue;
    }
    i32 pos = s[Phase] >> 16;
    i32 neighbor = pos + 1 == s[SampleCount] ? 0 : pos + 1;
    i32 pcm = interpolate(s[Pcm + pos], s[Pcm + neighbor], s[Phase] & 65535);
    // Each stage has unity maximum, with truncation toward zero.
    i32 voiced = pcm * scale(s[Velocity]) * scale(s[Volume]) / 16384;
    const i32 fixed = voiced * scale(s[Trim]) / 128;
#if MM_FORMAT == 1
    output[i] = static_cast<mm::Sample>(fixed);
#else
    output[i] = mm::from_float(fixed * (1.0f / 32768));
#endif
    s[Phase] += s[Step];
    if (s[Phase] >= end) s[Phase] -= end;  // At least two frames, 2x maximum.
  }
}
}
