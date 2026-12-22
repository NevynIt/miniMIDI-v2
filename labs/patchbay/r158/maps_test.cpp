#include "maps.hpp"
#include <cassert>
#include <vector>
using namespace r158::midi;
int main() {
  Input in = Input::factory();
  Output out{};
  std::vector<Event> wire, direct;
  auto send = [&](Event e) { wire.push_back(e); };
  auto thru = [&](Event e) { direct.push_back(e); };
  auto internal = [&](unsigned n, Event e) {
    assert(e.status >= 0xf0 || !(e.status & 15));
    out.route(n, e, send);
  };
  for (unsigned n = 1; n <= 16; ++n) {
    in.receive(
        {42, std::uint8_t(0x8f + n), 60, 100},
        [&](unsigned c, Event e) {
          assert(c == n);
          internal(c, e);
        },
        thru);
    assert(direct.at(n - 1).status == 0x8f + n);
  }
  in.active = 0;
  in.cables[15] = 0;
  out.channels[0] = bit(4);
  out.channels[9] = bit(6);
  auto play = [&](unsigned char s, unsigned char v = 100) {
    in.receive({42, s, 60, v}, internal, thru);
  };
  play(0x90);
  play(0x99);
  play(0x9f);
  assert(in.active == (bit(1) | bit(10) | bit(16)));
  assert(wire.size() == 2 && wire[0].status == 0x93 && wire[1].status == 0x95);
  wire.clear();
  in.cables[9] |= bit(1);
  out.channels[0] |= bit(6);
  play(0x90);
  play(0x99);
  play(0x99, 0);
  play(0x80, 1);
  assert(wire.size() == 10 && wire[2].status == 0x93 && wire[4].status == 0x95);
  assert(wire[5].status == 0x93 && !wire[5].b && wire[8].status == 0x83);
  assert(wire[8].time == 42 && wire[8].a == 60 && wire[8].b == 1);
  auto count = direct.size();
  play(0xf8);
  assert(in.systemActive && direct.size() == count && wire.size() == 10);
  in.system = bit(2);
  out.system = bit(2);
  play(0xf8);
  assert(wire.size() == 11 && wire.back().status == 0xf8 && out.systemActive);
  assert(out.active == (bit(4) | bit(6)));
}
