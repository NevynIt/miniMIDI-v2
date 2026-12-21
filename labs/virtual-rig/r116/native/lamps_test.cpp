#include "lamps.hpp"
#include <cassert>
#include <cstdio>

int main() {
  using r96::Packet;
  static live::Panel p;
  p.init();
  p.setPage(live::Device);
  r116::Lamps lamps;
  unsigned sent = 0;
  Packet received[56]{};
  const Packet tag{0x1b, 0xb0, 119, 42};
  auto write = [&](const Packet &msg) {
    assert(sent < 56);
    received[sent++] = msg;
    return true;
  };
  auto busy = [](const Packet &) { return false; };
  constexpr unsigned pc = 21;
  for (const auto &other :
       {Packet{0x0b, 0xb0, 119, 42}, Packet{0x19, 0x90, 0, 127},
        Packet{0x1b, 0xb0, 48, 1}, Packet{0x1b, 0xb0, 119, 0}})
    assert(!lamps.accept(other, pc, 0));
  for (int i = 0; i < 20; i++)
    lamps.capture(p);
  lamps.pump(pc, 0, write);
  assert(!sent);
  // Start close to the 32-bit microsecond wrap. A second request is consumed
  // without interrupting the first. Busy writes cannot skip a lamp.
  const unsigned now = 0xfffff000;
  assert(lamps.accept(tag, pc, now));
  for (unsigned k = 0; k < 10; k++) {
    lamps.capture(p);
    lamps.pump(pc, now + k * 1000, write);
  }
  assert(!sent);
  assert(lamps.accept({0x1b, 0xb0, 119, 43}, pc, now + 10000));
  lamps.capture(p);
  lamps.pump(pc, now + 11000, busy);
  assert(!sent);
  for (unsigned k = 12; k < 26; k++) {
    auto before = sent;
    lamps.pump(pc, now + k * 1000, write);
    assert(sent == before + 4);
  }
  assert(sent == 56 && received[0] == tag);
  for (unsigned i = 0; i < 55; i++)
    assert(received[1 + i] == live::panelPacket(i, p.lamp(i)));
  // A new connection, a stalled consumer or a late request cannot resume
  // the previous reply. Verify the panel was untouched before trying again.
  for (int test = 0; test < 2; test++) {
    sent = 0;
    assert(lamps.accept(tag, pc, 0));
    for (unsigned k = 0; k < 11; k++)
      lamps.capture(p);
    lamps.pump(pc, 11000, write);
    assert(sent == 4);
    lamps.pump(test ? pc : 53, test ? 180001 : 12000, write);
    lamps.pump(pc, 190000, write);
    assert(sent == 4);
  }
  assert(p.page == live::Device && p.t == 2 && !p.m.frames && !p.m.queued);
  sent = 0;
  p.turn(0, 8);
  assert(lamps.accept(tag, 53, 250000));
  for (unsigned k = 0; k < 25; k++) {
    lamps.capture(p);
    lamps.pump(53, 250000 + k * 1000, write);
  }
  assert(sent == 56);
  for (unsigned i = 0; i < 55; i++)
    assert(received[1 + i] == live::panelPacket(i, p.lamp(i)));
  printf("R116 native lamp service passed, %zu bytes, 55/55 fresh after loss, "
         "busy, expiry and wrap.\n",
         sizeof(lamps));
}
