#pragma once
#include <cstdint>

// One owner serializes calls on a mounted FatFs volume. No renderer, flash or
// block driver in this service. The harness supplies a disposable memory disk.
namespace r65 {
constexpr unsigned MaxName = 24;
constexpr unsigned Limit = 12; // bounded Files view for this experiment
struct Tone {
  uint8_t level = 100, first = 0, monitor = 0, record = 0;
};
struct Saved {
  char name[MaxName + 1]{};
  unsigned generation = 0;
  Tone tone{};
  char side() const { return (generation & 1) ? 'A' : 'B'; }
};
struct Session {
  Saved source{}, pending{}, boot{}, entries[Limit]{};
  Tone edit{};
  unsigned count = 0;
  uint32_t volume = 0,
           sourceVolume = 0; // ID provided by the verified mount owner
  bool dirty = false, mounted = false, writable = false, playing = false,
       armed = false;
};
extern Session session;
enum class Result {
  Ok,
  Missing,
  Name,
  Invalid,
  Stale,
  New,
  Replace,
  Confirm,
  Failed,
  Uncertain,
  Full,
  Dirty,
  BuiltIn,
  ReadOnly
};
bool valid_name(const char *);
void detach();
Result attach(uint32_t volume, bool startup, bool allowWrites = false);
Result load(const char *name, bool discard = false);
Result edit(Tone tone);
Result preview(const char *name);
void cancel();
Result confirm(bool overwrite);
Result choose_boot(const char *name);
uint32_t crc32(const uint8_t *bytes, unsigned size, uint32_t seed = 0);
#ifdef R65_SEED
bool provision(); // seal a clean copy only in the native fixture builder
#endif
} // namespace r65
