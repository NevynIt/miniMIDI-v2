#pragma once
#include "../../D02/final/contract.hpp"
#include "contract.hpp"

namespace scope_demo {
using namespace minimidi;
using namespace minimidi::hal;

// Offline exclusive resource assignment. One region per simultaneous lane.
// Account for payload and lane separately from owner scratch.
struct Budget {
  unsigned channels, bytes;
};
template <class T, std::size_t N>
constexpr bool reserve(Budget &budget, T (&)[N], unsigned channel,
                       unsigned lead, unsigned required) {
  constexpr auto cost = sizeof(Lane<T>) + sizeof(T) * N;
  if (channel >= 32 || !(budget.channels & (1u << channel)) ||
      budget.bytes < cost || !required || lead < required)
    return false;
  budget.channels &= ~(1u << channel);
  budget.bytes -= cost;
  return true;
}

using Trace = Pixels<32, 2, Format::mono, 5>;
using Edges = Controls<2>;
// A dedicated gate endpoint. Each batch starts and ends low.
inline Status pulse(Edges &edges, unsigned rise, unsigned fall) {
  if (rise > fall || fall >= 32)
    return Status::invalid;
  if (edges.size())
    return Status::busy;
  auto first = edges.append(Kind::gate, 0, 1, rise);
  if (first != Status::ok)
    return first;
  return edges.append(Kind::gate, 0, 0, fall);
}
inline bool draw(const Edges &edges, Trace &tile) {
  tile = {};
  for (unsigned i = 0; i < edges.size(); ++i) {
    const auto &e = edges[i];
    if (e.kind != Kind::gate || !tile.put(e.offset, e.x ? 0 : 1, 255, 255, 255))
      return false;
  }
  return true;
}

// The PB job has no storage handle. One 32-frame planar channel.
// Forward scheduled events on one prepared route, preserving offsets.
inline bool process(const Pcm &in, Pcm &out, const MidiWindow &rx,
                    MidiWindow &tx) {
  if (tx.size())
    return false;
  for (unsigned i = 0; i < rx.size(); ++i) {
    const auto &e = rx[i];
    if (tx.append(e.port, e.message, e.offset) != Delivery::ok)
      return false;
  }
  for (unsigned i = 0; i < 32; ++i)
    out.sample[i] = in.sample[i] / 2;
  return true;
}
} // namespace scope_demo
