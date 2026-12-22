#pragma once
#include "fixture.hpp"
#include "prepare.hpp"

// Media names are relative to a NEW directory. Source Tide stays in place.
// One physical file per distinct window. All mappings share the copies.
namespace r142 {
constexpr Form tideForm{512, tide::frames, 48000, 24, 2};
struct Wave {
  const char *name;
  Target target;
};
inline constexpr Wave waves[] = {
    {"S00.WAV", {0, 0, false, false}}, {"S12.WAV", {1, 0, false, false}},
    {"S24.WAV", {2, 0, false, false}}, {"S06.WAV", {0, 0, false, true}},
    {"S18.WAV", {1, 0, false, true}},  {"U00.WAV", {0, 2, true, false}},
    {"U12.WAV", {1, 2, true, false}},  {"U24.WAV", {2, 2, true, false}}};
constexpr unsigned waveCount = sizeof(waves) / sizeof(Wave);

struct Patch {
  const char *name, *xml;
};
#define R142_BEGIN                                                             \
  "<DecentSampler>\n <groups volume=\"-3dB\" attack=\"0.003\" "                \
  "release=\"0.070\">\n  <group>\n"
#define R142_Z(w, r, a, b)                                                     \
  "   <sample path=\"" w ".WAV\" rootNote=\"" #r "\" loNote=\"" #a             \
  "\" hiNote=\"" #b "\"/>\n"
#define R142_END "  </group>\n </groups>\n</DecentSampler>\n"
inline constexpr Patch patches[] = {
    {"Straight.dspreset", R142_BEGIN R142_Z("S00", 60, 36, 90) R142_END},
    {"Octaves.dspreset",
     R142_BEGIN R142_Z("S00", 60, 36, 60) R142_Z("S12", 72, 61, 72)
         R142_Z("S24", 84, 73, 90) R142_END},
    {"Dense.dspreset",
     R142_BEGIN R142_Z("S00", 60, 36, 60) R142_Z("S06", 66, 61, 66)
         R142_Z("S12", 72, 67, 72) R142_Z("S18", 78, 73, 78)
             R142_Z("S24", 84, 79, 90) R142_END},
    {"Loop.dspreset",
     R142_BEGIN "   <sample path=\"U00.WAV\" rootNote=\"60\" loNote=\"36\" "
                "hiNote=\"90\" end=\"2559\" loopEnabled=\"true\" "
                "loopStart=\"314\" loopEnd=\"1778\"/>\n" R142_END},
    {"Small.dspreset",
     R142_BEGIN R142_Z("U00", 60, 36, 60) R142_Z("U12", 72, 61, 72)
         R142_Z("U24", 84, 73, 90) R142_END}};
#undef R142_BEGIN
#undef R142_END
#undef R142_Z
constexpr unsigned fileCount = waveCount + sizeof(patches) / sizeof(Patch);
inline const char *name(unsigned i) {
  return i < waveCount ? waves[i].name : patches[i - waveCount].name;
}
inline unsigned length(unsigned i) {
  return i < waveCount ? layout(tideForm, waves[i].target).bytes
                       : unsigned(strlen(patches[i - waveCount].xml));
}
inline unsigned estimate() {
  unsigned n = 0;
  for (unsigned i = 0; i < fileCount; i++)
    n += length(i);
  return n;
}
template <class Read, class Write, class Service>
bool prepareFile(Prepare &work, unsigned i, Read read, Write write,
                 Service service, unsigned block = 2048) {
  if (i >= fileCount || !service())
    return false;
  if (i >= waveCount)
    return write(reinterpret_cast<const uint8_t *>(patches[i - waveCount].xml),
                 length(i));
  return work.convert(tideForm, waves[i].target, read, write, service, block) &&
         !work.clipped;
}
} // namespace r142
