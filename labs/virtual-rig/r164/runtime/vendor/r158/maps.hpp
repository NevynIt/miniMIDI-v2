// R151 short maps, scoped for integration. Frame stamps widened for long takes.
#pragma once
#include <array>
#include <cstdint>

namespace r158::midi {
using Mask = std::uint16_t;
constexpr Mask bit(unsigned n) { return n && n <= 16 ? Mask(1u << (n - 1)) : 0; }
struct Event {
  std::uint64_t time;
  std::uint8_t status, a, b;
};
template <class F> void each(Mask mask, F send) {
  for (unsigned n = 1; n <= 16; ++n)
    if (mask & bit(n))
      send(n);
}

struct Output {
  std::array<Mask, 16> channels{}; // indexed by internal cable minus one
  Mask system{};
  Mask active{};
  bool systemActive{};

  template <class Send> void emit(Event e, Send send) {
    if (e.status >= 0xf0)
      systemActive = true;
    else
      active |= bit(1 + (e.status & 15));
    send(e);
  }
  template <class Send> void route(unsigned cable, Event e, Send send) {
    if (!bit(cable) || e.status < 0x80)
      return;
    if (e.status >= 0xf0) {
      if (system & bit(cable))
        emit(e, send);
      return;
    }
    each(channels[cable - 1], [&](unsigned ch) {
      e.status = (e.status & 0xf0) | (ch - 1);
      emit(e, send);
    });
  }
};

struct Input {
  std::array<Mask, 16> cables{}; // indexed by external channel minus one
  Mask system{};
  Mask active{};
  bool systemActive{};
  static Input factory() {
    Input in{};
    for (unsigned n = 1; n <= 16; ++n)
      in.cables[n - 1] = bit(n);
    return in;
  }
  template <class Internal, class Thru>
  void receive(Event e, Internal route, Thru thru, bool thruSystem = false) {
    if (e.status < 0x80)
      return;
    Mask destinations = system;
    if (e.status >= 0xf0) {
      systemActive = true;
      if (thruSystem)
        thru(e);
    } else {
      unsigned ch = 1 + (e.status & 15);
      active |= bit(ch);
      destinations = cables[ch - 1];
      thru(e);
      e.status &= 0xf0;
    }
    each(destinations, [&](unsigned cable) { route(cable, e); });
  }
};
} // namespace r158::midi
