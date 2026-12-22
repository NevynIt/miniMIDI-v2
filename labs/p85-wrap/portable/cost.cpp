// Linkable sizing probe: all controller entry points with an actual sink.
// Application storage, debug I/O and synth are intentionally excluded.
#include "p85.hpp"
namespace {
volatile uint32_t checksum;
void receive(void *, const p85::Event &e) {
  checksum += uint32_t(e.frame) + e.target + e.status + e.data1 + e.data2 + e.pocketNote();
}
bool admit(void *, const p85::Scene &s) { return s.parts[0].program != 127; }
p85::Surface surface(48000, receive, nullptr, admit);
} // namespace
extern "C" uint32_t exercise(uint64_t frame, uint8_t *bytes, unsigned n, p85::Profile *staging) {
  if (!bytes || !staging || n < 10)
    return 0;
  if (p85::load(*staging, bytes, n))
    surface.attach(frame, *staging);
  surface.input(frame, bytes[0], bytes[1], bytes[2]);
  surface.latch(frame, bytes[3]);
  surface.control(frame, {p85::Action(bytes[4]), bytes[5]}, bytes[6]);
  surface.apply(frame, staging->scene);
  surface.sustain(frame, bytes[7]);
  surface.lights(bytes[8]);
  surface.advance(frame + 192);
  auto k = surface.key(bytes[9]);
  auto used = p85::save(surface.profile(), bytes, n);
  if (!used)
    surface.detach(frame + 193);
  return checksum + k.rgb + unsigned(used) + surface.state().loops + surface.mirror().note;
}
