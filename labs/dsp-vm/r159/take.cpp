// The same caller runs headless on desktop, WASM and freestanding Thumb.
#include "preflight.hpp"
#include "rack.hpp"
#include <new>
using namespace mm159;
#ifndef LARGE
using Player = Rack<4, 3>;
#else
using Player = Rack<16, 16>;
#endif
static constexpr Event score[] = {{0, 1, 0x90, 50, 94},
                                  {317, 1, 0x90, 57, 100},
                                  {1820, 1, 0xb0, 64, 127},
                                  {2047, 1, 0x80, 50, 0},
                                  {2357, 1, 0x90, 57, 0},
                                  {4097, 1, 0xc0, unsigned(Sound::Cascade), 0},
                                  {4122, 1, 0x90, 69, 117},
                                  {4122, 10, 0x90, 36, 127},
                                  {4210, 10, 0x80, 36, 0},
                                  {6900, 1, 0xb0, 74, 38},
                                  {8101, 1, 0xb0, 64, 0},
                                  {11223, 1, 0x80, 69, 0},
                                  {12400, 10, 0x90, 42, 99},
                                  {12448, 10, 0x80, 42, 0},
                                  {17281, 1, 0xc0, unsigned(Sound::Brass), 0},
                                  {17281, 1, 0x90, 64, 101},
                                  {18480, 10, 0x90, 38, 124},
                                  {18481, 10, 0x80, 38, 0},
                                  {23006, 1, 0xc0, unsigned(Sound::Velvet), 0},
                                  {23009, 1, 0x90, 62, 103},
                                  {23020, 1, 0x80, 64, 0},
                                  {28000, 1, 0x80, 62, 0},
                                  {33623, 1, 0xc0, unsigned(Sound::Hybrid), 0},
                                  {33623, 1, 0x90, 57, 85},
                                  {37000, 1, 0x80, 57, 0},
                                  {38403, 10, 0x90, 36, 124},
                                  {38500, 10, 0x80, 36, 0}};
alignas(Player) static uint8_t bytes[sizeof(Player)];
static Player *player;
static unsigned cursor;
static Sample buf[512];
static unsigned hash;
static unsigned peak;
extern "C" unsigned start() {
#ifndef LARGE
  if (!preflight(*new (bytes) Player))
    return 0;
#endif
  player = new (bytes) Player;
  cursor = 0;
  hash = 2166136261u;
  peak = 0;
  if (player->configure(1, 2, 3) != Status::ok || player->configure(10, 1, 1) != Status::ok ||
      player->load(10, Sound::Kit) != Status::ok)
    return 0;
  return sizeof(Player);
}
extern "C" unsigned trace() {
  return cursor == std::size(score) && !player->demand().voices && player->demand().pages == 2 &&
                 peak == 4
             ? hash
             : 0;
}
extern "C" const Sample *render(unsigned n) {
  if (n > 256)
    return nullptr;
  unsigned done = 0;
  while (done < n) {
    auto t = player->frame();
    while (cursor < std::size(score) && score[cursor].frame == t) {
      auto &e = score[cursor++];
      auto s = player->send(e);
      if (s != Status::ok)
        return nullptr;
      auto d = player->demand();
      peak = std::max(peak, d.voices);
      if (t == 4122 && e.slot == 10 && (d.voices != 4 || d.vmVoices != 1 || d.draining != 1))
        return nullptr;
      for (unsigned x : {unsigned(t), unsigned(e.slot), unsigned(e.status), unsigned(e.a),
                         unsigned(e.b), d.pages, d.voices, d.draining, d.vmVoices})
        hash = (hash ^ x) * 16777619u;
    }
    unsigned len = n - done;
    if (cursor < std::size(score))
      len = std::min(len, unsigned(score[cursor].frame - t));
    player->render(buf + 2 * done, len);
    done += len;
  }
  return buf;
}
#ifdef HOST
#include <cstdio>
#include <cstdlib>
int main(int argc, char **argv) {
  unsigned block = argc == 2 ? std::atoi(argv[1]) : 48;
  auto size = start();
  if (!size || !block || block > 256)
    return 1;
  for (unsigned t = 0; t < 48000; t += block) {
    unsigned n = std::min(block, 48000 - t);
    auto p = render(n);
    if (!p || std::fwrite(p, 4, n, stdout) != n)
      return 2;
  }
  std::fprintf(stderr, "player %u bytes, page %u, voice %u, peak %u, events %u, trace %08x\n", size,
               unsigned(player->demand().bytesPerPage), unsigned(player->demand().bytesPerVoice),
               peak, cursor, trace());
  return trace() ? 0 : 3;
}
#endif
