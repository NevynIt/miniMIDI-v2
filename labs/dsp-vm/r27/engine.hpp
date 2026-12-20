#pragma once
#include "dsp/vm.hpp"
#include "signals.hpp"

namespace undertow {
struct Row {
#define FIELD(name) Sample name;
#include "trace.inc"
#undef FIELD
};
enum Score { Takeover, Straight, Jump };
class Machine {
  dsp::VM filter;
  Sources source;
  Follower drum, bass;
  Arp arp;
  Glass voice;
  Taps taps;
  Room room;
  Echo echo;
  sweep::Hold hold;
  sweep::Linear glide;
  sweep::Inbox inbox;
  std::span<const sweep::Write> events;
  bool smooth;
  void publish(Row &r, unsigned frame, sweep::Values lanes);
  void mix(Row &r);

public:
  unsigned cursor = 0, clips = 0;
  Patch patch;
  explicit Machine(Score score = Takeover, bool glide = true);
  bool process(std::span<Row> rows);
};
} // namespace undertow
