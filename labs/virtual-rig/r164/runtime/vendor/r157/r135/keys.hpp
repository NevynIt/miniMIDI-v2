#pragma once
#include <cstdint>

namespace r135 {
enum class Key : uint8_t {
  Open,
  Close,
  Move,
  Page,
  Bank,
  Pick,
  Enter,
  Back,
  Builtin,
  Cancel,
  Program,
  Panic
};
} // namespace r135
