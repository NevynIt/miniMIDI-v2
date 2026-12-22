#pragma once
#include <cstdint>
#include <string_view>

namespace live {
#if __has_include("kit_roles.inc")
#include "kit_roles.inc"
#else
// The portable distribution can also be consumed without the Lua build step.
inline constexpr char kitDefinition[] =
    "ROLES 0123456701234567012345670123456701234567012345670123456701234567";
#endif

constexpr int drumIndex(int n) { return (n + 64 - 36) & 63; }
// The same sound moves to a different key when the base kit changes.
constexpr int drumSound(int kit, int n) {
  return (kit * 8 + drumIndex(n)) & 63;
}

// Instrument metadata. There are no APC palette values in the instrument.
struct DrumRoles {
  uint8_t packed[32]{};
  constexpr int role(int kit, int n) const {
    int id = drumSound(kit, n);
    return (packed[id / 2] >> (4 * (id % 2))) & 7;
  }
  constexpr bool read(std::string_view record) {
    if (record.size() != 70 || record.substr(0, 6) != "ROLES ")
      return false;
    DrumRoles next;
    for (int i = 0; i < 64; ++i) {
      unsigned r = record[6 + i] - '0';
      if (r >= 8)
        return false;
      next.packed[i / 2] |= r << (4 * (i % 2));
    }
    *this = next;
    return true;
  }
};
static_assert(sizeof(DrumRoles) == 32);
static_assert(DrumRoles{}.read(kitDefinition),
              "Invalid Kit instrument definition");
inline constexpr DrumRoles factoryRoles = [] {
  DrumRoles roles;
  roles.read(kitDefinition);
  return roles;
}();
} // namespace live
