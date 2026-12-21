#pragma once
#include "dsp/rack.hpp"

// One card-free instrument. Only the two table accessors need the Studio
// overlay. Input is a validated, ordered Rack event window. Output is a wide
// mono sum.
namespace starter {
using dsp::Event;
using dsp::Phase;
using dsp::Sample;
static_assert(DSP_PHASE_BITS == 32 && DSP_FIXED && DSP_PRECISION == 16);
Phase pitch(unsigned key);
Sample fm(Phase p);
enum Wave { Next, Compact, Shared };
constexpr int Attack = 960, Decay = 2880, Hold = 19661, Release = 9601;
constexpr int Gentle = 2048, Original = 6554;

template <Wave W> inline Sample wave(Phase p) {
  if constexpr (W == Next)
    return dsp::sine(p);
  if constexpr (W == Shared)
    return fm(p);
  // 256 signed samples, no repeated endpoint. Keep all phase bits for pitch.
  static constexpr Sample points[]
      __attribute__((section(".time_critical.r64_points"))) = {
#include "compact.inc"
      };
  static_assert(std::size(points) == 256);
  unsigned i = p >> 24;
  int a = points[i], delta = points[(i + 1) & 255] - a;
  return Sample(a + ((delta * int((p >> 9) & 32767) + 16384) >> 15));
}

// The stock ADSR truncates the signed distance from the segment start.
// Carry the remainder so no floating point or divide is needed per frame.
struct Voice {
  enum Stage : uint8_t { Idle, Rise, Fall, Held, Tail };
  Phase phase, step;
  uint32_t age;
  uint16_t route, left, divisor, carry, fraction;
  Sample velocity, level, stride;
  Stage stage;
  bool sustained;

  void segment(Stage next, int to, int frames) {
    stage = next;
    left = divisor = frames;
    carry = 0;
    int distance = std::abs(to - level);
    fraction = distance % frames;
    stride = (to < level ? -1 : 1) * (distance / frames);
  }
  bool advance() {
    if (stage == Idle || stage == Held)
      return stage == Held;
    level += stride;
    carry += fraction;
    if (carry >= divisor) {
      carry -= divisor;
      level += stage == Rise ? 1 : -1;
    }
    if (!--left) {
      if (stage == Rise)
        segment(Fall, Hold, Decay);
      else if (stage == Fall)
        stage = Held;
      else
        stage = Idle;
    }
    return stage != Idle;
  }
};

template <Wave W, unsigned N = 8> struct Keys {
  static_assert(N > 0 && N <= 16);
  // Keep a stolen press until its matching release. N is the retired marker.
  struct Press {
    uint16_t route;
    uint8_t key, slot;
  };
  Press down[48]{};
  uint16_t pedals[32]{};
  unsigned held = 0, pedalCount = 0;
  uint32_t clock = 0;
  Voice voices[N]{};

  void reset() { *this = {}; }
  unsigned active() const {
    unsigned n = 0;
    for (auto &v : voices)
      n += v.stage != Voice::Idle;
    return n;
  }
  void release(Voice &v) {
    v.age = ++clock;
    v.sustained = false;
    v.segment(Voice::Tail, 0, Release);
  }
  unsigned choose() const {
    unsigned best = 0;
    for (unsigned i = 0; i < N; ++i) {
      auto &v = voices[i], &old = voices[best];
      if (!v.stage)
        return i;
      bool tail = v.stage == Voice::Tail;
      if (tail != (old.stage == Voice::Tail) ? tail
                                             : clock - v.age > clock - old.age)
        best = i;
    }
    return best;
  }
  // Cold MIDI edits. GCC -O3 unrolled the bounded ledger into >9 KiB on M33.
#if defined(__GNUC__) && !defined(__clang__)
  __attribute__((optimize("Os")))
#endif
  void
  apply(const Event &e) {
    if (unsigned(e.a) > 127 || unsigned(e.b) > 127)
      return;
    uint16_t route = e.source * 32 + e.channel;
    auto end = pedals + pedalCount;
    auto pedal = std::find(pedals, end, route);
    if (e.type == Event::On && e.b) {
      if (held == std::size(down)) {
        reset();
        return;
      } // Same bound as Rack.
      unsigned slot = choose();
      for (unsigned i = 0; i < held; ++i)
        if (down[i].slot == slot)
          down[i].slot = N;
      down[held++] = {route, uint8_t(e.a), uint8_t(slot)};
      auto &v = voices[slot];
      v.age = ++clock;
      v.route = route;
      v.sustained = false;
      v.step = pitch(e.a);
      v.velocity = dsp::midiLevel(e.b);
      v.segment(Voice::Rise, 32767, Attack); // Keep phase and level on a steal.
    } else if (e.type == Event::Off || e.type == Event::On) {
      for (unsigned j = 0; j < held; ++j) {
        auto p = down[j];
        if (p.route != route || p.key != e.a)
          continue;
        std::move(down + j + 1, down + held, down + j);
        --held;
        if (p.slot < N) {
          auto &v = voices[p.slot];
          if (pedal != end)
            v.sustained = true;
          else
            release(v);
        }
        break;
      }
    } else if (e.type == Event::CC && e.a == 64) {
      if (e.b >= 64) {
        if (pedal == end && pedalCount < std::size(pedals))
          pedals[pedalCount++] = route;
      } else if (pedal != end) {
        *pedal = pedals[--pedalCount];
        for (auto &v : voices)
          if (v.sustained && v.route == route)
            release(v);
      }
    } else if (e.type == Event::Panic)
      reset();
    else if (e.type == Event::Disconnect ||
             (e.type == Event::CC && (e.a == 120 || e.a == 123))) {
      auto match = [&](unsigned r) {
        return (!e.source || unsigned(e.source) == r / 32) &&
               (!e.channel || unsigned(e.channel) == r % 32);
      };
      held = std::remove_if(down, down + held,
                            [&](Press p) { return match(p.route); }) -
             down;
      pedalCount = std::remove_if(pedals, end, match) - pedals;
      for (auto &v : voices)
        if (v.stage && match(v.route)) {
          if (e.type == Event::CC && e.a == 123)
            release(v);
          else
            v = {};
        }
    }
  }

  __attribute__((section(".time_critical.r64_render"))) void
  render(std::span<int> out, std::span<const Event> events, int gain = Gentle) {
    // Studio's packed FM table has amplitude 0.9. Match gains before comparing.
    if constexpr (W != Next)
      gain = (10 * gain + 4) / 9;
    unsigned start = 0;
    std::fill(out.begin(), out.end(), 0);
    while (start < out.size()) {
      while (!events.empty() && events.front().frame == int(start)) {
        apply(events.front());
        events = events.subspan(1);
      }
      unsigned stop = events.empty() ? out.size() : events.front().frame;
      if (stop <= start || stop > out.size())
        return;
      for (auto &v : voices)
        if (v.stage) {
          for (unsigned i = start; i < stop && v.advance(); ++i) {
            auto x = dsp::scale(wave<W>(v.phase), v.velocity);
            v.phase += v.step;
            out[i] += dsp::scale(dsp::scale(x, v.level), gain);
          }
        }
      start = stop;
    }
  }
};
} // namespace starter
