// Adapt R161/full.cpp to print one selected root into a portable WAV section.
// A different library remains an immutable source, never an edited project.
#include "imports.hpp"
#include <cstring>
#include <vector>

bool prepareBank(const uint8_t *source, unsigned size, const char *name, unsigned preset,
                 std::vector<uint8_t> &wave) {
  mm161::Project project;
  std::vector<uint8_t> bundle;
  if (size >= 4 && !memcmp(source, "RIFF", 4)) {
    bundle.resize(size + 4096);
    mm161::Builder b(bundle.data(), bundle.size(), 1);
    name = "Library.sf2";
    if (!b.add(name, source, size))
      return false;
    size = b.finish();
    source = bundle.data();
  }
  if (!size || project.open(source, size) != mm161::Status::ok)
    return false;
  mm161::Imports imports(project);
  auto io = imports.io();
  r134::Reader reader;
  r134::Slot slot;
  r134::Stage stage;
  if (slot.prepare(reader, io, name, preset, 1) != r134::Error::ok || !stage.activate(slot, 1) ||
      reader.audit(io, slot.s) != r134::Error::ok)
    return false;
  stage.note(60, 103);
  wave.resize(44);
  uint8_t buf[r134::Chunk];
  for (unsigned i = 0; i < 4000; i++) {
    if (i == 3600)
      stage.off(60);
    while (slot.player.request()) {
      auto q = slot.player.cache.request;
      if (!slot.s.read(io, q, buf) || !slot.supply(1, q, buf))
        return false;
    }
    int16_t l[48], r[48];
    stage.render48(l, r);
    for (unsigned j = 0; j < 48; j++)
      for (auto s : {l[j], r[j]}) {
        wave.push_back(s & 255);
        wave.push_back(uint16_t(s) >> 8);
      }
    if (!slot.player.active() && i > 8)
      break;
  }
  if (slot.player.active() || slot.player.stats.starved)
    return false;
  auto put = [&](unsigned pos, uint32_t v) { memcpy(wave.data() + pos, &v, 4); };
  memcpy(wave.data(), "RIFF", 4);
  memcpy(wave.data() + 8, "WAVEfmt ", 8);
  memcpy(wave.data() + 36, "data", 4);
  put(4, wave.size() - 8);
  put(16, 16);
  put(20, 0x20001);
  put(24, 48000);
  put(28, 192000);
  put(32, 0x100004);
  put(40, wave.size() - 44);
  return true;
}
