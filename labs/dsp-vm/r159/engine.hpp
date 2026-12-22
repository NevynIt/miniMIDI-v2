#pragma once
#include <cstddef>
#include <cstdint>

namespace mm159 {
using Sample = int16_t;
constexpr unsigned Rate = 48000;
enum class Status : uint8_t {
  ok,
  invalid,
  unavailable,
  malformed,
  memory,
  draining,
  voices,
  disabled,
  busy,
  time,
  unsupported
};
const char *reason(Status);
enum class Sound : uint8_t {
  Tines,
  Script,
  Brass,
  Cascade,
  Velvet,
  Kit,
  Hybrid,
  Count,
  External = 255
};
const char *name(Sound);

// Version 1 little-endian wire record. A unit is an installed kernel ID or
// a straight-line DVM sample hook. No addresses, allocator or ABI-specific enums.
enum : uint8_t {
  Bypass = 0,
  Drive = 2,
  FM1 = 4,
  FM5 = 5,
  FM32 = 6,
  FM2 = 7,
  Pole = 8,
  Drum = 16,
  VM = 255
};
struct Op {
  uint8_t id, a, b, c;
};
struct Unit {
  uint8_t kind = 0, count = 0;
  uint8_t literal[4][4]{};
  Op code[24]{};
};
struct Patch {
  uint8_t version = 1, colour = 46, pan = 64, amount[2] = {64, 64};
  Unit voice{}, insert[2]{};
};
static_assert(sizeof(Patch) == 347 && alignof(Patch) == 1);
const Patch *stock(Sound);
Status validate(const Patch &);
struct State {
  uint32_t r[21]{};
};
namespace detail {
void attack(State &, const Unit &, unsigned key);
Sample synth(State &, const Unit &, unsigned colour);
Sample process(State &, const Unit &, Sample in, unsigned knob);
} // namespace detail
// Also usable for external mono buses. One independent instance per channel.
class Insert {
  Unit code{};
  State state{};

public:
  Status load(const Unit &);
  Sample tick(Sample in, uint8_t knob) {
    return detail::process(state, code, in, knob > 127 ? 127 : knob);
  }
  void reset() { state = {}; }
};
} // namespace mm159
