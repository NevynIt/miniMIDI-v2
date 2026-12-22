#include "p85.hpp"
#include <cstdio>

static void sink(void *, const p85::Event &e) {
  if (e.kind == p85::Kind::Local || e.kind == p85::Kind::Drum)
    std::printf("%llu %s %u %02x %u %u\n", (unsigned long long)e.frame,
                e.kind == p85::Kind::Local ? "part" : "GM", e.target, e.status, e.data1, e.data2);
}

int main() {
  static p85::Surface piano(48000, sink);
  static p85::Profile profile;
  profile.device = p85::usb(0x1234, 0xabcd);
  profile.lights = 1;
  if (!piano.attach(0, profile))
    return 1;
  piano.input(0, 176, 67, 127); // Commands
  piano.input(0, 144, 23, 100); // Upper
  piano.input(0, 128, 23, 0);
  piano.input(0, 144, 83, 100); // Hold Scale
  piano.input(0, 144, 90, 100); // G major
  piano.input(0, 128, 90, 0);
  piano.input(0, 128, 83, 0);
  piano.input(0, 144, 65, 90); // physical F4 plays F-sharp
  auto key = piano.key(65);
  if (!key.held || key.rgb != 0xffda38)
    return 2;
  piano.control(4800, {p85::Action::Beat, 0}, true);
  piano.control(5000, {p85::Action::Beat, 0}, false);
  piano.advance(30000);
  piano.detach(36000);
  return piano.sounding() != 0;
}
