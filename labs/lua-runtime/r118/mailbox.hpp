#pragma once
#include "console.hpp"
#include <atomic>

namespace r118 {
// A single credit. Only USB reads/writes the physical port. One complete
// musical command per block at most. A slow reader can only stall its own edits.
class Mailbox {
  enum Phase : unsigned { idle, posted, returned };
  std::atomic<unsigned> phase{idle};
  std::atomic<u32> current{};
  Command request{};
  u32 owner = 0;
  struct Body {
    u8 data[68]{}, n{};
    Code code{};
    void make(const Command &, Code c, const u8 *p = nullptr, unsigned count = 0) {
      code = c;
      n = u8(count);
      if (n) std::memcpy(data, p, n);
    }
  } result;

public:
  // USB owner. Never reset a pending slot from this side.
  void session(u32 fresh) { current.store(fresh, std::memory_order_release); }
  bool post(const Command &c) {
    u32 g = current.load(std::memory_order_relaxed);
    if (!g || phase.load(std::memory_order_acquire) != idle) return false;
    owner = g;
    request = c;
    phase.store(posted, std::memory_order_release);
    return true;
  }
  bool take(Reply &reply, unsigned space) {
    if (phase.load(std::memory_order_acquire) != returned) return false;
    if (current.load(std::memory_order_relaxed) != owner) {
      phase.store(idle, std::memory_order_release);
      return false;
    }
    if (space < 14 + 2u * result.n) return false;
    reply.make(request, result.code, result.data, result.n);
    phase.store(idle, std::memory_order_release);
    return true;
  }
  // Music owner. Never encodes text or waits for space. The generation
  // snapshot defines which complete commands made the cutoff for this block.
  void step(Console &console, u32 block, bool exclusive = false, const r117::Fit *fit = nullptr) {
    bool ready = phase.load(std::memory_order_acquire) == posted;
    auto session = current.load(std::memory_order_acquire);
    console.session(session);
    console.begin(block);
    if (!ready) return;
    if (owner != session) {
      phase.store(idle, std::memory_order_release);
      return;
    }
    char op = request.op;
    if (exclusive && (op == 'P' || op == 'T' || op == 'F' || op == 'D' || op == 'C'))
      result.make(request, Code::busy);
    else
      console.handle(request, result, fit);
    phase.store(returned, std::memory_order_release);
  }
};
} // namespace r118
