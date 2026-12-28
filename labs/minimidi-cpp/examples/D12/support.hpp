#pragma once
#include <minimidi/distributed.hpp>
namespace stage {
using namespace minimidi;
using namespace minimidi::distributed;

// One bit per frame, earliest frame in the least significant bit.
inline Payload<4> rails(const Pcm &input) noexcept {
  Payload<4> map{};
  for (unsigned f = 0; f < 32; ++f) {
    auto x = input.sample[f];
    if (x == 32767 || x == -32768)
      map.bytes[f / 8] |= 1u << (f % 8);
  }
  return map;
}

// One planar PCM16 block, low byte first, independent of host byte order.
inline Payload<64> encode(const Pcm &input) noexcept {
  Payload<64> p{};
  for (unsigned f = 0; f < 32; ++f) {
    auto u = std::uint16_t(input.sample[f]);
    p.bytes[2 * f] = std::uint8_t(u);
    p.bytes[2 * f + 1] = std::uint8_t(u >> 8);
  }
  return p;
}
inline int sample(const Payload<64> &p, unsigned f) noexcept {
  int n = p.bytes[2 * f] + 256 * p.bytes[2 * f + 1];
  return n < 32768 ? n : n - 65536;
}

// Separate lanes. Price a 36-byte diagnostic header plus 8 framing bytes.
// Include service and skew in the caller's worst-case arrival budget.
template <unsigned N, unsigned Slots, std::size_t M>
constexpr bool admit(Route r, Id available, const Reservation (&lane)[M],
                     unsigned worstFrames, unsigned ram) {
  if (!r.valid() || !fits(available, lane) || r.lead >= Slots ||
      worstFrames > std::uint64_t(r.lead) * 32 ||
      sizeof(Receiver<N, Slots>) > ram)
    return false;
  for (auto row : lane)
    if (row.channel == r.channel && row.writer == r.grant.ticket.node) {
      unsigned bytes = 0;
      for (auto bits = row.mask; bits; bits >>= 1)
        bytes += (bits & 1u) * 64;
      return N <= bytes && bytes - N >= 44;
    }
  return false;
}
// Each row is a distinct producer at one decoder. Fan out after decoding.
template <std::size_t N> constexpr bool distinct(const Route (&sources)[N]) {
  for (std::size_t i = 0; i < N; ++i) {
    if (!sources[i].valid())
      return false;
    for (std::size_t j = 0; j < i; ++j)
      if (sources[i].grant.ticket.matches(sources[j].grant.ticket) &&
          sources[i].channel == sources[j].channel)
        return false;
  }
  return true;
}
} // namespace stage
