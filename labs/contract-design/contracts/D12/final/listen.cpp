#include "support.hpp"
using namespace stage;

namespace {
float mix[96000];
unsigned rejected[4];
int triangle(unsigned f) {
  int i = f & 1023;
  return i < 256 ? i : i < 768 ? 512 - i : i - 1024;
}
} // namespace
extern "C" unsigned misses(unsigned beat) {
  return beat < 4 ? rejected[beat] : 0;
}
extern "C" float *render(unsigned mode) {
  if (mode > 2)
    return nullptr;
  // Two blocks of pre-roll. The simulated wire normally delivers before
  // the effective cut. For one beat inject late or retired packets instead.
  constexpr Grant live{{77, 1, 2, 10}, 0};
  constexpr Route route{live, 10, 2};
  constexpr Reservation lane[] = {{10, 1, 3}};
  static_assert(admit<64, 4>(route, 3, lane, 63, 512));
  Sender<64> sender(route);
  Receiver<64, 4> rx(route, 2);
  for (auto &n : rejected)
    n = 0;
  constexpr unsigned steps[] = {6, 8, 10, 8};
  for (unsigned b = 0; b < 3000; ++b) {
    unsigned beat = b / 750;
    Pcm voice{};
    for (unsigned f = 0; f < 32; ++f)
      voice.sample[f] = triangle((32 * b + f) * steps[beat]) * 24;
    Packet<64> pkt{};
    if (!sender.send(b, encode(voice), pkt))
      return nullptr;
    bool late = beat == 2 && mode == 1;
    bool stale = beat == 2 && mode == 2;
    if (stale)
      --pkt.ticket.generation;
    if (!late && rx.receive(pkt) != (stale ? Result::stale : Result::ok))
      return nullptr;
    Payload<64> output{};
    auto status = rx.take(b + 2, output);
    if (status == Result::gap)
      ++rejected[beat];
    else if (status != Result::ok)
      return nullptr;
    if (late && rx.receive(pkt) != Result::late)
      return nullptr;
    for (unsigned f = 0; f < 32; ++f) {
      unsigned i = b * 32 + f, t = i % 24000;
      float attack = t < 192 ? t / 192.f : 1.f;
      float fade = (23999 - t) / 24000.f;
      int bass = triangle(i * 3) * 16;
      mix[i] = (bass + sample(output, f)) * (attack * fade * fade / 32768.f);
    }
  }
  return mix;
}
