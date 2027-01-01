// MM2S uses one module allocation for a directly linked program. Its working
// state and track buffers start after the processor's module pool (ADR 0023).
#pragma once
#include "boot.hpp"
#include <cstring>
#include <cstdint>
#include "hardware/sync.h"

namespace mm {
inline bool loadShared(const Boot &b, u8 *arena, u32 capacity, bool panel,
                       Entry &rack, Entry &controller, u32 chip = 2) {
  constexpr u32 origin = 0x20010000;
  if (capacity > 520 * 1024 || b.size < 56 || b.size > capacity)
    return false;
  const auto *meta = b.group + b.size - 56;
  const auto *tail = meta + 32;
  const u32 modules = word(meta), unit = word(meta + 4),
            buffers = word(meta + 8), other = word(meta + 12),
            state = word(meta + 16), rings = word(meta + 20),
            panelPC = word(meta + 24), offset = b.address - origin,
            size = word(tail + 20), count = word(tail + 8) >> 16,
            pc = word(tail + 16);
  if (word(tail) != 0x53324d4d || word(tail + 4) != abi || tail[8] != chip ||
      tail[9] != Q15 || word(tail + 12) != origin || word(meta + 28) ||
      (unit != 1024 && unit != 2048) || ((modules | buffers | other) & 1023) ||
      ((size | state | rings) & 7) || modules > capacity || buffers > capacity ||
      state > capacity || other > capacity || rings > buffers ||
      modules + buffers + state + other > capacity || offset >= modules ||
      offset % unit || (reinterpret_cast<uintptr_t>(arena) % unit) ||
      ((b.size + unit - 1) / unit) * unit > modules - offset ||
      size > b.size - 56 || size + 4 * count + 56 != b.size ||
      !(pc & 1) || pc >= size || (panel ? (!(panelPC & 1) || panelPC >= size)
                                       : panelPC != 0))
    return false;
  // Validate all sites against the immutable package before changing SRAM.
  const auto *sites = b.group + size;
  u32 next = 0;
  for (u32 i = 0; i < count; ++i) {
    const auto at = word(sites + 4 * i);
    if ((at & 3) || at < next || at > size - 4 ||
        word(b.group + at) - origin > size + state + rings)
      return false;
    next = at + 4;
  }
  auto *code = arena + offset;
  auto *work = arena + modules;
  // A serial replacement can arrive at the front of this same allocation.
  // Move the validated sites with the code before zeroing any working state.
  if (b.group == arena + 32) {
    std::memmove(code, b.group, b.size);
    sites = code + size;
  } else std::memcpy(code, b.group, size);
  std::memset(work, 0, state + rings);
  for (u32 i = 0; i < count; ++i) {
    const auto at = word(sites + 4 * i);
    const auto target = word(code + at) - origin;
    auto *address = target < size ? code + target : work + (target - size);
    std::memcpy(code + at, &address, sizeof(u32));
  }
  __dsb();
  __isb();
  rack = reinterpret_cast<Entry>(code + pc);
  controller = panel ? reinterpret_cast<Entry>(code + panelPC) : nullptr;
  return true;
}
} // namespace mm
