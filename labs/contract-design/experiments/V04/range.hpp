#pragma once
#include "D07/final/contract.hpp"

namespace v04 {
using minimidi::hal::Status;
using minimidi::storage::Window;

// One owner, one dedicated engine. The device retains addresses until
// retirement.
template <class W, class Device> struct Port {
  W &window;
  Device &device;
  typename W::Ticket echo{};
  Port(W &w, Device &d) : window(w), device(d) {}
  Port(const Port &) = delete;
  Status submit() noexcept {
    if (window.pending() || !device.free())
      return Status::busy;
    typename W::Request q;
    auto s = window.start(q, echo);
    if (s != Status::ok)
      return s;
    if (!device.launch(q.data, q.offset, q.bytes))
      return window.finish(echo, 0);
    return Status::accepted;
  }
  Status collect() noexcept {
    if (!window.pending())
      return Status::idle;
    unsigned bytes = 0;
    if (!device.retire(bytes))
      return Status::busy;
    return window.finish(echo, bytes);
  }
};
constexpr bool fits(unsigned batch, unsigned bytes, unsigned span) {
  return batch && batch <= 2048 && bytes && bytes <= span;
}
} // namespace v04
