// Standalone offline example. Substitute this for the digital harness, never
// allocate a second Live player alongside the travel firmware.
#include "check.hpp"
namespace {
struct NoDevices {
} bus;
r96::Host<NoDevices> host(bus);
r101::Digital digital;
r97::Speaker<r101::Digital> sink(digital);
r101::Ingress<r101::Digital> ingress{sink};
r101::Player<r101::Digital> player(sink);
r108::Check check;
} // namespace

int main(int argc, char **) {
  host.observe = [](const r96::Event &e) { return ingress.observe(e); };
  host.disconnected = [](r96::Origin o) { ingress.disconnect(o); };
  if (argc == 1)
    player.init();
  else
    player.init(mmb1::embedded, 0); // invalid bank, expected synth
  while (check.step(host, player) == r108::Check::more) {
  }
  check.finish(host, player);
  return check.result == r108::Check::complete && !sink.armed() &&
                 !host.online(r96::Origin::Replay)
             ? 0
             : int(check.result) + 1;
}
