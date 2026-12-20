// R26. Single producer owns the window until it freezes. No callbacks to a reader.
#pragma once
#include <cstdint>

namespace inspect {
using Frame = uint32_t;
enum class Link : uint8_t { Transport, Echo, Mix, Drive, Count };
enum class Lane : uint8_t { Colour, Pan, Count };
enum class Port : uint8_t { All, Score, SynthTag, ReturnTag, Control, Repeat, Count };

struct Selection {
  Frame first, count;
  Link link;
  Lane lane;
  Port port;
};
struct Event {
  Frame frame, origin;
  Port port;
  uint8_t order, status, key, value;
};
// raw is the signed pre-saturation value at the selected output.
struct Point {
  int16_t dry, wet, target, read;
  int32_t raw;
};
static_assert(sizeof(Point) == 12);
struct Signals {
  int16_t direct, bypass, echo, mix;
  int32_t echoRaw, mixRaw;
  int16_t colourTarget, colourRead, panTarget, panRead;
  Point select(Link link, Lane lane) const {
    const bool pan = lane == Lane::Pan;
    Point p{bypass, mix, pan ? panTarget : colourTarget, pan ? panRead : colourRead, mixRaw};
    switch (link) {
    case Link::Transport:
      p.dry = direct;
      p.wet = bypass;
      p.raw = bypass;
      break;
    case Link::Echo:
      p.wet = echo;
      p.raw = echoRaw;
      break;
    case Link::Drive:
      p.dry = echo;
      break;
    default:
      break;
    }
    return p;
  }
};

enum class Phase { Empty, Armed, Ready, Gap };
template <unsigned Max = 8192, unsigned Rows = 64> struct Window {
  static_assert(Max > 0 && Rows > 0);
  Point points[Max];
  Event events[Rows];
  Phase phase = Phase::Empty;
  Selection selection{};
  unsigned written = 0, used = 0, lost = 0;

  // Failed rearm leaves the last completed take intact. A frozen take belongs
  // to the caller until explicit rearm. There is no background drain.
  bool arm(Selection s) {
    if (phase == Phase::Armed || !s.count || s.count > Max || s.first > UINT32_MAX - s.count ||
        s.link >= Link::Count || s.lane >= Lane::Count || s.port >= Port::Count)
      return false;
    selection = s;
    written = used = lost = 0;
    phase = Phase::Armed;
    return true;
  }
  bool accepts(Frame f) {
    if (phase != Phase::Armed || (!written && f < selection.first))
      return false;
    if (f != selection.first + written) {
      phase = Phase::Gap;
      return false;
    }
    return true;
  }
  // Events at a frame precede that frame's sample. Preserve insertion order.
  void record(Event e) {
    if (!accepts(e.frame) || (selection.port != Port::All && selection.port != e.port))
      return;
    if (used == Rows) {
      if (lost != UINT32_MAX)
        ++lost;
      return;
    }
    events[used++] = e;
  }
  void sample(Frame f, const Signals &s) {
    if (!accepts(f))
      return;
    points[written++] = s.select(selection.link, selection.lane);
    if (written == selection.count)
      phase = Phase::Ready;
  }
  bool finish() {
    if (phase == Phase::Armed)
      phase = Phase::Gap;
    return phase == Phase::Ready;
  }
};
using Take = Window<>;
} // namespace inspect
