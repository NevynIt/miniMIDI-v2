// Run in the directory containing Night.mmp. No playback device.
#include "mm161.hpp"
#include <cassert>
#include <cstdio>
#ifdef EMBED
static const uint8_t night[] = {
#include "night.inc"
};
#else
#include "file.hpp"
#endif
using namespace mm161;
static Project project;
static Stream voice;
static uint32_t phrase(const char *path, unsigned key) {
  assert(voice.load(project, path, 60) == Status::ok);
  uint32_t crc = ~0u, peak = 0;
  int16_t block[96];
  for (uint64_t frame = 0; frame < 192000; frame += 48) {
    if (frame == 0)
      assert(voice.note(key, 103) == Status::ok);
    if (frame == 180000)
      voice.off(key);
    assert(voice.service() == Status::ok);
    voice.render(block, 48);
    for (int x : block) {
      unsigned a = x < 0 ? -x : x;
      if (a > peak)
        peak = a;
    }
    crc = update(crc, reinterpret_cast<uint8_t *>(block), sizeof block);
  }
  assert(!voice.active() && peak && peak < 32768 && !voice.underruns);
  std::printf("%s key=%u peak=%u reads=%u bytes=%u S16LR=%08x\n", path, key,
              unsigned(peak), voice.reads, voice.readBytes, unsigned(~crc));
  return ~crc;
}
int main() {
#ifdef EMBED
  assert(project.open(night, sizeof night) == Status::ok);
#else
  File file;
  assert(file.open("Night.mmp"));
  assert(project.open(file.source()) == Status::ok);
#endif
  uint8_t controls[4];
  assert(project.read("part.bin", 0, controls, sizeof controls));
  assert(phrase("Wood.wav", controls[0]) != 0);
  assert(phrase("Dusk.wav", controls[1]) != 0);
  assert(phrase("Dusk.wav", controls[2]) != 0);
  assert(phrase("Dusk.wav", controls[3]) != 0);
  voice.panic();
  return 0;
}
