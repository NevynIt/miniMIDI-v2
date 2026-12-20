#include "native.cpp"
#include "trial.hpp"
#include <cstdio>

namespace {
int16_t audio[900000];
struct Offline {
  unsigned at = 0;
  void sample(int16_t x) { audio[at++] = x; }
  unsigned read() { return 0; }
  void mark() {}
  void service() {}
  void check(trial::Stats &) {}
  unsigned depth() { return 0; }
};
} // namespace
extern "C" const int16_t *samples() {
  return audio;
}
extern "C" const trial::Packet *execute(unsigned id, unsigned w, unsigned render) {
  if (id >= std::size(trial::cases) || (w != 32 && w != 48 && w != 64) ||
      trial::cases[id].frames > std::size(audio))
    return nullptr;
  Offline clock;
  trial::player.run(id, w, render, 0, clock);
  return &trial::player.packet;
}
#ifndef __EMSCRIPTEN__
int main(int argc, char **argv) {
  if (argc != 4) return 1;
  auto *p = execute(std::atoi(argv[1]), std::atoi(argv[2]), std::atoi(argv[3]));
  if (!p || p->s.error) return 2;
  std::fwrite(p, 1, sizeof(p->s) + 4 * p->s.words, stdout);
  if (p->s.render) std::fwrite(samples(), sizeof(int16_t), p->s.frames, stdout);
}
#endif
