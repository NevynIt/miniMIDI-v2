// Unlimited-speed browser reference. Only generated Tide data can be loaded.
#include "audio.hpp"
#include "manifest.hpp"
#include "score.hpp"
#include <emscripten/emscripten.h>
namespace {
using namespace r142;
using namespace r134;
struct Item {
  const char *name;
  uint8_t *data;
  unsigned bytes;
};
Item bank[fileCount + 2];
uint8_t media[4755739], page[Chunk];
int16_t audio[96 * durationMs];
Slot slot;
Reader reader;
Prepare work;
bool built;
bool init() {
  if (built)
    return true;
  auto hash = [](Item x) { return ~samples::update(~0u, x.data, x.bytes); };
  bank[0] = {"TIDE.WAV", media, tide::bytes};
  bank[1] = {"Tide.dspreset", media + tide::bytes, tide::small};
  if (!tide::generate(false, 0, media, tide::bytes) ||
      !tide::generate(true, 0, bank[1].data, tide::small) ||
      hash(bank[0]) != waveCRC || hash(bank[1]) != presetCRC ||
      tide::bytes + tide::small + estimate() != sizeof media)
    return false;
  auto read = [](unsigned at, uint8_t *p, unsigned n) {
    if (at > tide::bytes || n > tide::bytes - at)
      return false;
    memcpy(p, media + at, n);
    return true;
  };
  unsigned cursor = tide::bytes + tide::small;
  for (unsigned i = 0; i < fileCount; i++) {
    Item &x = bank[i + 2];
    x = {name(i), media + cursor, length(i)};
    auto write = [&](const uint8_t *p, unsigned n) {
      if (n > sizeof media - cursor)
        return false;
      memcpy(media + cursor, p, n);
      cursor += n;
      return true;
    };
    if (!prepareFile(work, i, read, write, [] { return true; }) ||
        media + cursor != x.data + x.bytes || hash(x) != checks[i])
      return false;
  }
  built = true;
  return true;
}
Item lookup(const char *p) {
  for (auto x : bank)
    if (!strcmp(p, x.name))
      return x;
  return {};
}
IO io{nullptr,
      [](void *, const char *p, Stamp &s) {
        s = {lookup(p).bytes, 1};
        return s.size != 0;
      },
      [](void *, const char *p, unsigned at, uint8_t *d, unsigned n) {
        auto x = lookup(p);
        if (!x.data || at > x.bytes || n > x.bytes - at)
          return false;
        memcpy(d, x.data + at, n);
        return true;
      },
      nullptr};
} // namespace
extern "C" EMSCRIPTEN_KEEPALIVE int16_t *
reference(unsigned patch, unsigned mode, unsigned n, uint32_t expected) {
  if (patch > 5 || mode > 3 || !n || n > 8 || !init())
    return nullptr;
  const char *path = patch ? patches[patch - 1].name : bank[1].name;
  Stage engine{};
  if (slot.prepare(reader, io, path, 0, 1, 56) != Error::ok ||
      !engine.activate(slot, 1))
    return nullptr;
  for (unsigned t = 0; t < durationMs; t++) {
    tick(engine, t, Pattern(mode), n);
    for (unsigned i = 0; i < 64 && slot.player.request(); i++) {
      auto q = slot.player.cache.request;
      if (!slot.s.read(io, q, page) || !slot.supply(1, q, page))
        return nullptr;
    }
    int16_t l[48], r[48];
    engine.render48(l, r);
    for (unsigned i = 0; i < 48; i++) {
      audio[t * 96 + 2 * i] = l[i];
      audio[t * 96 + 2 * i + 1] = r[i];
    }
  }
  uint32_t hash =
      ~samples::update(~0u, reinterpret_cast<uint8_t *>(audio), sizeof audio);
  return !slot.player.stats.starved && hash == expected ? audio : nullptr;
}
