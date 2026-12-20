#include "common.hpp"
#include "expected.h"
#include "song.hpp"
// Own SDK reset vector, stack, IRQ handlers, watchdog, and I2C responder.
int main() {
  watchdog_enable(1400, false);
  const auto *pcm = reinterpret_cast<const int16_t *>(at(Slot + 16384));
  if (!full(Journal, 0x41))
    restart();
  if (!full(Journal + 3 * 256, 0x42)) {
    // First trial's explicit fault injection at actual application entry.
    if (!mark(2, 0x73))
      restart();
    while (true)
      tight_loop_contents();
  }
  if (mix(pcm, 48) != SONG48 || mix(pcm, 60) != SONG60)
    restart();
  if (!full(Journal + 5 * 256, 0x64) && !mark(5, 0x64))
    restart();
  pins();
  i2c_slave_init(i2c1, 0x31, event);
  while (true) {
    watchdog_update();
    unsigned n = receive();
    if (!n)
      continue;
    if (n != 5) {
      publish("LOCKED");
      continue;
    }
    switch (packet[2]) {
    case 'S':
      publish("B 50447350C057631C SAMPLER CONFIRMED");
      break;
    case 'R':
      restart();
    case 'M':
    case 'N': {
      char result[] = "MIX 00000000";
      number(result + 4, mix(pcm, packet[2] == 'M' ? 48 : 60));
      publish(result);
      break;
    }
    default:
      publish("LOCKED");
    }
  }
}
