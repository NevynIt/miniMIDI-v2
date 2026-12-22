#pragma once
#include "graph.hpp"

namespace r158 {
// MIDI 1.0 USB event packet, supplied as four bytes by the class driver.
inline Byte cin(Byte status) {
  if (status < 0xf0)
    return status >> 4;
  if (status >= 0xf8)
    return 15;
  return length(status) == 1 ? 5 : length(status);
}
inline bool packet(Byte cable, const Event &e, Byte (&out)[4]) {
  if (cable > 15 || !valid(e))
    return false;
  out[0] = Byte((cable << 4) | cin(e.status));
  out[1] = e.status;
  out[2] = e.a;
  out[3] = e.b;
  return true;
}
inline Code incoming(Graph &g, Ticket ticket, Byte cable, Frame frame, const Byte (&data)[4]) {
  if (data[0] >> 4 != cable)
    return Code::Invalid;
  auto kind = data[0] & 15;
  if (kind == 4 || kind == 6 || kind == 7 || (kind == 5 && data[1] == 0xf7))
    return Code::Unsupported;
  auto n = length(data[1]);
  if (!n || cin(data[1]) != kind)
    return Code::Invalid;
  return g.receive(ticket, {frame, data[1], Byte(n >= 2 ? data[2] : 0), Byte(n >= 3 ? data[3] : 0)});
}

// One stream per serial input. Timestamp the completing byte. Reset on loss/panic.
class Decoder {
  Byte status{}, first{}, used{};
  bool exclusive{};

public:
  void reset() { *this = {}; }
  Code feed(Graph &g, Ticket t, Frame frame, Byte x) {
    if (x >= 0xf8)
      return g.receive(t, {frame, x, 0, 0});
    if (x & 128) {
      bool end = exclusive && x == 0xf7;
      reset();
      if (end)
        return Code::Ok;
      if (x == 0xf0)
        exclusive = true;
      if (!length(x))
        return Code::Unsupported;
      if (length(x) == 1)
        return g.receive(t, {frame, x, 0, 0});
      status = x;
      return Code::Ok;
    }
    if (exclusive)
      return Code::Ok;
    if (!status)
      return Code::Invalid;
    if (length(status) == 3 && !used) {
      first = x;
      used = 1;
      return Code::Ok;
    }
    Event e{frame, status, used ? first : x, Byte(used ? x : 0)};
    used = 0;
    if (status >= 0xf0)
      status = 0;
    return g.receive(t, e);
  }
};
} // namespace r158
