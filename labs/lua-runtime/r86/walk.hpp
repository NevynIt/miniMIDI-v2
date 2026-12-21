#pragma once
#include "replay.hpp"
namespace atlas {
// The same edits drive the guided browser walk and the recorded failure trace.
// One caller owns time. Do not advance it inside a gesture.
inline bool walk(Surface &s, unsigned index, unsigned block) {
  auto send = [&](Midi m) { deliver(s, m, block); };
  auto key = [&](bool down) { send({0, down ? 144 : 128, 71, down ? 95 : 0}); };
  auto tap = [&](int n) {
    send({1, 144, n, 127});
    send({1, 128, n, 0});
  };
  auto chord = [&](int n) {
    send({1, 144, 98, 127});
    tap(n);
    send({1, 128, 98, 0});
  };
  auto runaway = [&]() { return s.install(space, Policy::Live, mm::asset("runaway.lua")); };
  switch (index) {
  case 0:
    key(true);
    break;
  case 1:
    choose(space, send);
    tap(5);
    break;
  case 2:
    choose(voice, send);
    send({0, 176, 1, 32});
    break;
  case 3:
    choose(space, send);
    break;
  case 4:
    if (!s.configure(Policy::Live)) return false;
    send({1, 176, 49, 3});
    break;
  case 5:
    if (!runaway()) return false;
    send({1, 176, 49, 1});
    break;
  case 6:
    send({1, 176, 49, 1});
    key(false);
    break;
  case 7:
    choose(voice, send);
    send({1, 176, 49, 1});
    break;
  case 8:
    key(true);
    send({0, 176, 64, 127});
    key(false);
    choose(space, send);
    break;
  case 9:
    if (!runaway()) return false;
    send({1, 176, 49, 1});
    chord(81);
    break;
  case 10:
    chord(91);
    if (!s.install(space, Policy::Live)) return false;
    send({1, 176, 49, 127});
    break;
  case 11:
    return s.configure(Policy::Dormant);
  default:
    return false;
  }
  return true;
}
} // namespace atlas
