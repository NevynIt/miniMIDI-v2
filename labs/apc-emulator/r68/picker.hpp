#pragma once
#include <stdint.h>

// One instance per paired APC. The owner resolves the device identity and
// filters repeated panel edges. Times use a common monotonic millisecond clock.
namespace apc::map {
enum Result : unsigned {
  PedalDown = 1,
  PedalUp = 2,
  Opened = 4,
  Cancelled = 8,
  Chosen = 16,
  SelectMode = 32,
  Unassigned = 64,
  AlreadyDown = 128
};
enum class Input {
  Tick,
  Musical,
  Pedal,
  Shift,
  Select,
  PadDown,
  PadUp,
  AbortPad,
  Back,
  Next,
  Strategy,
  Probes,
  Reset
};
constexpr unsigned graceMs = 40, pages = 10, positions = 40, startPage = 6;
constexpr int indexOf(int note) { return (4 - note / 8) * 8 + note % 8; }
static_assert(indexOf(32) == 0 && indexOf(7) == 39);

struct Picker {
  enum class Pedal { Up, Waiting, Playing, Chord };
  Pedal pedal = Pedal::Up;
  bool cross = false, probes = false, shift = false, spent = false, selecting = false;
  bool waitingSelect = false;
  uint32_t since = 0;
  unsigned page = startPage, previous = 3;
  int candidate = -1;
  bool modified() const { return shift && !spent; }
  unsigned count() const { return probes ? positions : pages; }
  unsigned toggle() {
    selecting = !selecting;
    candidate = -1;
    spent = true;
    return selecting ? Opened : Cancelled;
  }
  unsigned go(unsigned next) {
    candidate = -1;
    if (next >= count())
      return Unassigned;
    selecting = false;
    if (next == page)
      return Cancelled;
    previous = page;
    page = next;
    return Chosen;
  }
  unsigned flush() {
    if (waitingSelect) {
      waitingSelect = false;
      return SelectMode;
    }
    if (pedal != Pedal::Waiting)
      return 0;
    pedal = Pedal::Playing;
    return PedalDown;
  }

  unsigned input(Input kind, int value, uint32_t now) {
    if (kind == Input::Reset) {
      const auto result = (pedal == Pedal::Playing ? PedalUp : 0u) | (selecting ? Cancelled : 0u);
      pedal = Pedal::Up;
      selecting = shift = spent = waitingSelect = false;
      candidate = -1;
      return result;
    }
    // Never reorder the pedal behind the key it was intended to sustain.
    unsigned result = now - since >= graceMs ? flush() : 0u;
    switch (kind) {
    case Input::Musical:
      return result | flush();
    case Input::Pedal:
      if (value) {
        if (pedal != Pedal::Up)
          break;
        if (!cross) {
          pedal = Pedal::Playing;
          return result | PedalDown;
        }
        if (modified()) {
          pedal = Pedal::Chord;
          return result | toggle();
        }
        pedal = Pedal::Waiting;
        since = now;
      } else {
        if (pedal == Pedal::Waiting)
          result |= flush();
        if (pedal == Pedal::Playing)
          result |= PedalUp;
        pedal = Pedal::Up;
      }
      break;
    case Input::Shift:
      if (shift == bool(value))
        break;
      shift = value;
      spent = false;
      if (!shift)
        break;
      if (cross && pedal == Pedal::Waiting) {
        pedal = Pedal::Chord;
        return result | toggle();
      }
      if (!cross && waitingSelect) {
        waitingSelect = false;
        return result | toggle();
      }
      if (cross && pedal == Pedal::Playing)
        result |= AlreadyDown;
      break;
    case Input::Select:
      if (cross)
        return result | (value ? SelectMode : 0u);
      if (!value)
        return result | flush();
      if (modified())
        return result | toggle();
      waitingSelect = true;
      since = now;
      break;
    case Input::PadDown:
      if (selecting && candidate < 0 && unsigned(value) < positions) {
        candidate = indexOf(value);
        if (unsigned(candidate) >= count())
          result |= Unassigned;
      }
      break;
    case Input::PadUp:
      if (selecting && candidate >= 0 && unsigned(value) < positions && indexOf(value) == candidate)
        result |= go(unsigned(candidate));
      break;
    case Input::AbortPad:
      if (candidate >= 0 && unsigned(value) < positions && indexOf(value) == candidate)
        candidate = -1;
      break;
    case Input::Back:
      return result | go(selecting ? page : previous);
    case Input::Next:
      return result | go((page + 1) % count());
    case Input::Strategy:
      result |= flush();
      cross = value;
      if (selecting)
        result |= go(page);
      spent = shift;
      break;
    case Input::Probes:
      probes = value;
      candidate = -1;
      if (previous >= count())
        previous = startPage;
      if (page >= count()) {
        result |= go(startPage);
        previous = 3;
      }
      break;
    default:
      break;
    }
    return result;
  }
};

// Top row selects the kit. Four 2-by-2 blocks across, two down.
// Fixed touch positions make these velocities independent of the chosen kit.
struct Hit {
  unsigned voice, velocity;
};
constexpr Hit strike(unsigned i) {
  const unsigned x = i % 8, y = i / 8 - 1;
  return {4 * (y / 2) + x / 2, (y % 2 ? 32u : 96u) + (x % 2 ? (y % 2 ? 32u : 31u) : 0u)};
}
static_assert(strike(8).velocity == 96 && strike(9).velocity == 127 && strike(16).velocity == 32 &&
              strike(39).voice == 7);
} // namespace apc::map
