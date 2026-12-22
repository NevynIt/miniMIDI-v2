#pragma once
#include "fixtures.hpp"
#include "reader134.hpp"
namespace r135::fixture {
// In-memory file IO only for the optional direct-parser link. R136 replaces
// this type, retaining Reader134, Browser and the audio owner.
struct Catalog {
  Reader directory;
  unsigned metadata = 0, bytes = 0, revision = 1;
  bool mounted = true;
  u32 live = 0;
  void init() { directory.valid = true; }
  const char *resolve(u32 i) const {
    return mounted && i < sizeof(path) / sizeof(*path) ? path[i] : nullptr;
  }
  static const u8 *find(const char *p, unsigned &size) {
    if (!std::strcmp(p, path[Unknown])) {
      // Exercise the real metadata parser and resident loop refusal.
      static constexpr char loop[] =
          R"(<DecentSampler><groups><group loopEnabled="true" loopStart="300" loopEnd="1899">)"
          R"(<sample path="NIGHT 8/Bells/Chime.wav" rootNote="72"/></group></groups></DecentSampler>)";
      size = sizeof(loop) - 1;
      return reinterpret_cast<const u8 *>(loop);
    }
    if (!std::strcmp(p, path[Atlas])) {
      size = sizeof atlasSource;
      return atlasSource;
    }
    if (!std::strcmp(p, path[AliasEast]) || !std::strcmp(p, path[AliasWest]))
      p = path[Reed];
    for (unsigned i = 0; i < 12; ++i)
      if (!std::strcmp(p, names[i])) {
        size = sizes[i];
        return originals[i];
      }
    return nullptr;
  }
  r134::IO io() {
    return {this,
            [](void *c, const char *p, r134::Stamp &s) {
              auto &self = *static_cast<Catalog *>(c);
              s.revision = self.revision;
              unsigned size = 0;
              bool ok = self.mounted && find(p, size);
              s.size = size;
              return ok;
            },
            [](void *c, const char *p, uint32_t offset, uint8_t *out, unsigned n) {
              auto &self = *static_cast<Catalog *>(c);
              unsigned size = 0;
              auto *data = find(p, size);
              if (!self.mounted || !data || n > 2048 || offset > size || n > size - offset)
                return false;
              std::memcpy(out, data + offset, n);
              ++self.metadata;
              self.bytes += n;
              return true;
            },
            [](void *c, u32 generation) {
              auto &self = *static_cast<Catalog *>(c);
              return self.mounted && (!self.live || self.live == generation);
            }};
  }
  void begin(const Query &q, Page &out, Program *p, u32 now) {
    directory.begin(q, out, p, now);
  }
  Notice poll(u32 now) { return directory.poll(now); }
  void cancel() { directory.cancel(); }
  unsigned spacingUs() const { return 34000; }
};
} // namespace r135::fixture
