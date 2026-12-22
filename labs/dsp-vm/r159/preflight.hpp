#pragma once
#include "rack.hpp"
namespace mm159 {
// Run before the reference score, using the same fixed memory. The held
// note survives both malformed input and a valid but unaffordable load.
template <class RackType> bool preflight(RackType &p) {
  auto ok = Status::ok;
  if (p.configure(1, 2, 2) != ok || p.configure(2, 2, 2) != ok || p.enable(2) != ok)
    return false;
  if (p.configure(10, 1, 1) != ok || p.enable(10) != Status::voices)
    return false;
  if (p.configure(10, 0, 1) != ok || p.enable(10) != ok || p.enable(3) != Status::memory)
    return false;
  if (p.send({0, 1, 0x90, 69, 106}) != ok)
    return false;
  for (int i = 0; i < 100; i++)
    p.tick();
  Patch image = *stock(Sound::Script);
  image.voice.code[0].b = 127;
  if (p.load(1, &image, sizeof image) != Status::malformed)
    return false;
  if (p.load(1, Sound::Brass) != Status::draining || p.assigned(1) != Sound::Tines)
    return false;
  if (p.send({100, 1, 0x80, 69, 0}) != ok)
    return false;
  p.disable(2);
  image = *stock(Sound::Cascade);
  if (p.load(1, &image, sizeof image) != ok)
    return false;
  image = {};
  if (p.demand().draining != 1 || p.applied(1)->voice.kind != VM ||
      p.sounding(0)->voice.kind != FM2)
    return false;
  int peak = 0;
  for (int j = 0; j < 4400; j++)
    peak = std::max(peak, int(p.tick().left));
  if (!peak || p.demand().draining || p.enable(3) != ok)
    return false;
  if (p.send({4500, 1, 0x90, 60, 106}) != ok)
    return false;
  for (int j = 0; j < 64; j++)
    p.tick();
  p.panic();
  auto x = p.tick();
  return !x.left && !x.right && !p.demand().voices;
}
} // namespace mm159
