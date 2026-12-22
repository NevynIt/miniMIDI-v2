#include "apc.hpp"
apc::Project<2> project;
apc::Feedback display;
apc::Lamps leds;
extern void send(void *, const apc::Event &);
extern bool write(const std::array<uint8_t, 4> &);
apc::Surface surface(project, 48000, send, nullptr);
bool run(apc::Frame f, const std::array<uint8_t, 4> &packet, int action) {
  if (action < 0)
    return surface.disconnect(f);
  if (action > 0) {
    leds.reset();
    return surface.connect(f);
  }
  if (!surface.usb(f, packet) || !surface.feedback(f, display))
    return false;
  leds.flush(display, write, 8);
  return true;
}
