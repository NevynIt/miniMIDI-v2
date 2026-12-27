#pragma once
#include "pcm.h"
#include "reader.hpp"
#include <cstdint>
#include <cstring>

// Offline v1. Borrow immutable source bytes. Never call from playback.
namespace media241 {
static_assert(FW_VERSION == 1 && FW_FRAMES == 32 && PCM230_VERSION == 1);
using B = uint8_t;
using U = uint32_t;
enum class Status {
  ready,
  malformed,
  unsupported,
  limit,
  missing,
  changed,
  io
};
inline const char *reason(Status s) {
  static const char *names[] = {"ready",   "malformed", "unsupported", "limit",
                                "missing", "changed",   "io"};
  return names[unsigned(s)];
}
struct Bytes {
  const B *p;
  U size;
};
struct Asset {
  view230 view;
  U rate, offset;
};
Status wave(Bytes, Asset &);
Status writeWave(const Asset &, B *, U, U &);
constexpr U EventCap = 256, MaxTick = 0xffffff;
struct Event {
  U tick;
  uint64_t frame;
  fw_midi midi;
  U tempo;
};
struct Score {
  Event entries[EventCap];
  U count, ppqn, endTick, rate;
  uint64_t endFrame;
};
Status midi(Bytes, U rate, Score &);
Status writeMidi(const Score &, B *, U, U &);
// Caller supplies a fresh candidate and workspace, never the active selection.
Status instrument(r134::Reader &, r134::IO, const char *, U ordinal,
                  U generation, r134::Selection &);
} // namespace media241
