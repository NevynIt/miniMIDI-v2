#pragma once
#include <minimidi/hal.hpp>
#include <minimidi/interaction.hpp>

namespace rehearsal {
using namespace minimidi;
using namespace minimidi::interaction;
using Level = Value<struct Percent, 0, 100>;
inline bool knob(Level &level, const hal::Control &c) noexcept {
  return c.kind == hal::Kind::axis && c.id == 3 && c.x >= 0 && c.x <= 65535 &&
         level.set((c.x * 100 + 32767) / 65535);
}
struct Patch {
  Byte port;
  bool operator==(const Patch &other) const noexcept {
    return port == other.port;
  }
};
inline bool route(Patch &p, const Byte &port) noexcept {
  if (port > 1)
    return false;
  p.port = port;
  return true;
}
using Board = Edits<Patch, Byte, 2>;
using Lamps = hal::Pixels<2, 1, hal::Format::rgb>;
inline bool paint(const Board &board, Lamps &lamps) noexcept {
  for (unsigned i = 0; i < 2; ++i)
    if (!lamps.put(i, 0, 0, i == board.read().port ? 255 : 0, 0))
      return false;
  return true;
}

// One-based inclusive score endpoints. One footswitch recalls a prepared pair.
struct Span {
  unsigned first, last;
  bool operator==(const Span &s) const noexcept {
    return first == s.first && last == s.last;
  }
};
inline bool selectSpan(Span &candidate, const Span &intent) noexcept {
  candidate = intent;
  return candidate.first && candidate.first <= candidate.last &&
         candidate.last <= 32;
}
using Editor = Edits<Span, Span, 1>;
inline unsigned advance(Span span, unsigned playhead) noexcept {
  return playhead < span.first || playhead >= span.last ? span.first
                                                        : playhead + 1;
}

// Reserve one receipt and one reducer invocation per accepted boundary slot.
template <class T> struct Capacity;
template <class S, class I, unsigned N> struct Capacity<Edits<S, I, N>> {
  static constexpr unsigned depth = N;
};
template <class Domain>
constexpr bool fits(unsigned memory, unsigned count, unsigned receipts,
                    unsigned cycles, unsigned inclusive) noexcept {
  return sizeof(Domain) <= memory && count &&
         count <= Capacity<Domain>::depth && count <= receipts && inclusive &&
         count <= cycles / inclusive;
}

struct Music {
  MidiWindow out{}, returns{};
  bool muted = false;
  bool externalSilence = false;
  void panic() noexcept {
    muted = true;
    externalSilence = true;
    out.clear();
    returns.clear();
  }
  bool resume() noexcept {
    if (externalSilence)
      return false;
    muted = false;
    return true;
  }
  bool press(Held<Byte> &key, Byte note, Patch patch) noexcept {
    if (muted || note >= 128 || out.room() < 2 || !key.capture(note))
      return false;
    return out.append(patch.port, {0x90, note, 90}, 31) == Delivery::ok;
  }
  bool release(Held<Byte> &key, Patch patch, bool connected) noexcept {
    return key.release([&](const Byte &note) noexcept {
      return connected && !muted &&
             out.append(patch.port, {0x80, note, 0}, 31) == Delivery::ok;
    });
  }
};
} // namespace rehearsal
