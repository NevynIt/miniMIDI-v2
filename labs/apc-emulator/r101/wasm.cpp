#include "player.hpp"
#include <emscripten.h>

namespace {
struct Local {
  bool device() { return true; }
  bool pio() { return false; }
} bus;
r96::Host<Local> host(bus);
r101::Digital digital;
r97::Speaker<r101::Digital> sink(digital);
r101::Ingress<r101::Digital> ingress{sink};
r101::Player<r101::Digital> player(sink);
auto &p = player.p;
int16_t frame[96], output[4096];
unsigned readAt = 96, peak = 0;
} // namespace
#define API extern "C" EMSCRIPTEN_KEEPALIVE
API const uint8_t *keyLights(int cable) {
  static uint8_t lights[73];
  p.keyLights(lights, cable);
  return lights;
}
API void init() {
  player.init();
  host.observe = [](const r96::Event &e) { return ingress.observe(e); };
  host.disconnected = [](r96::Origin o) { ingress.disconnect(o); };
  host.begin(false);
  host.pc();
}
API void disconnect() {
  host.detach(host.session(r96::Origin::Pc));
  player.drain(host);
  host.pc();
  readAt = 96;
}
API void input(unsigned cable, unsigned status, unsigned n, unsigned v) {
  // Virtual mk2 -> Alpha's native cable mapping. No browser device access.
  if (cable > 1 || n > 127 || v > 127)
    return;
  auto cin = uint8_t((cable ? 16 : 32) | (status >> 4));
  host.receive(host.session(r96::Origin::Pc),
               {cin, uint8_t(status), uint8_t(n), uint8_t(v)}, 0);
  player.drain(host);
  if (p.m.panic || (cable == 1 && n == 81))
    readAt = 96;
}
API int show() {
  if (!player.start(sink.stamp().epoch))
    return 0;
  readAt = 96;
  return 1;
}
API void bank(int on) {
  if (p.m.seq.transport().playing || !player.bank)
    return;
  p.lost();
  p.m.attacks.bind(nullptr, on ? &player.flash : nullptr);
  readAt = 96;
}
API int lamp(int i) {
  if (unsigned(i) >= 55)
    return 0;
  const auto a = live::panelPacket(i, p.lamp(i));
  return a[1] << 16 | a[2] << 8 | a[3];
}
// Show the scripted fingers without feeding a second key event to Live.
API unsigned fingers(unsigned base) {
  if (!player.showing || base > 127)
    return 0;
  unsigned mask = p.m.pedal[0] ? 1u << 25 : 0;
  for (unsigned i = 0; i < 25 && base + i < 128; ++i)
    if (p.keyOwner[base + i])
      mask |= 1u << i;
  return mask;
}
API int state(int field) {
  const auto &m = p.m;
  switch (field) {
  case 0:
    return m.seq.transport().playing;
  case 1:
    return m.panic;
  case 2:
    return player.showing;
  case 3:
    return player.cursor;
  case 4:
    return m.attacks.hits[1];
  case 5:
    return m.song.master;
  case 6:
    return p.page;
  case 7:
    return m.song.tempo;
  case 8:
    return m.attacks.source(8) == r99::Source::flash;
  case 9:
    return m.recording;
  case 10:
    return m.drops;
  case 11:
    return player.completed;
  case 12:
    return m.seq.head(0).enabled;
  case 13:
    return m.seq.head(1).enabled;
  case 14:
    return int(m.seq.transport().position / mini::step % 32);
  case 15:
    return peak;
  default:
    return 0;
  }
}
API const char *description() { return p.msg; }
// The browser requests multiples of 64. Keep every synthesis block at 48
// and deliver leftover frames first, including across musical boundaries.
API int16_t *render(unsigned chunks) {
  if (chunks > 32)
    return nullptr;
  peak = 0;
  for (unsigned i = 0; i < chunks * 128; ++i) {
    if (readAt == 96) {
      player.drain(host);
      player.render(frame);
      readAt = 0;
    }
    output[i] = frame[readAt++];
    peak = std::max(peak, unsigned(std::abs(int(output[i]))));
  }
  return output;
}
