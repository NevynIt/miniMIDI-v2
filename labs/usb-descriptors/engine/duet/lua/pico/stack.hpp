#pragma once
#include "station.hpp"
#include <cstring>
extern "C" bool call_lua(void *, bool (*)(void *), void *);
namespace mm {
// Core 0 only. One C stack serves all Lua states, including nested callbacks.
// A suspended Lua coroutine retains its VM stack in its own counted heap.
template <typename F> bool onStack(Station &s, F action) {
  if (s.usingWorkspace) return action();
  constexpr size_t bytes = 24 * 1024;
#ifdef MM_REUSE_BOOT_STACK
  if (!s.workspace) return false;
#else
  auto &pool = s.synth.memory;
  if (!s.workspace) {
    if (pool.free() < bytes) return false;
    s.workspace = static_cast<unsigned char *>(std::malloc(bytes));
    if (!s.workspace) return false;
    pool.stack = bytes;
    std::memset(s.workspace, 0xa5, bytes);
  }
#endif
  s.usingWorkspace = true;
  bool result = call_lua(
      s.workspace + bytes, [](void *ctx) { return (*static_cast<F *>(ctx))(); }, &action);
  s.usingWorkspace = false;
  // Check a low-water guard after each turn. The emulator test also reports
  // maximum observed use. A guard cannot prove absence of overflow.
  if (s.workspace[0] != 0xa5) __builtin_trap();
#ifndef MM_REUSE_BOOT_STACK
  if (!s.openMask) {
    std::free(s.workspace);
    s.workspace = nullptr;
    pool.stack = 0;
  }
#endif
  return result;
}
} // namespace mm
