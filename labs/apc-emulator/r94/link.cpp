// Link-only resource check. No hardware drivers or live communication.
#include "engine.hpp"
int main() {
  using namespace trio;
  if (!startReed())
    return 1;
  perform(APC, 1, 1, Panel, 176, 49, 1, 1);
  perform(Piano, 1, 1, Keybed, 144, 71, 87, 2);
  perform(Browser, 1, 1, Set, 0, 92, 0, 2);
  auto block = renderReed();
  return !block || !led(32) || readback()->instrument[0] != 3;
}
