#pragma once
#include <stdint.h>

// Identical single-owner interface for native, WASM and both firmware links.
// The three source IDs stand for three explicitly paired simulated surfaces.
namespace trio {
enum Source : unsigned { APC, Piano, Browser, Count };
enum Op : unsigned {
  Keybed,
  Panel,
  Set,
  Preset,
  Navigate,
  Focus,
  HoldFeedback,
  LateFeedback,
  Connect,
  Release,
  Panic
};
enum Result : unsigned {
  OK,
  Applied,
  NoChange,
  Conflict,
  OldFeedback,
  OldSession,
  Duplicate,
  Offline,
  Invalid,
  Unbound,
  Full
};
constexpr unsigned words = 20;
struct Report {
  uint32_t instrument[words];
  uint32_t peer[Count][words];
};
} // namespace trio

extern "C" {
unsigned startReed();
unsigned perform(unsigned source, unsigned session, unsigned sequence,
                 unsigned operation, unsigned a, unsigned b, unsigned c,
                 unsigned observed);
const trio::Report *readback();
const int16_t *renderReed(); // 64 interleaved stereo frames at 48 kHz
unsigned led(unsigned note); // APC cable 1, packed status << 8 | palette index
}
