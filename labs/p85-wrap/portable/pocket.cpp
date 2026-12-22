// End-to-end, digitally silent Linux replay. Link the unmodified Pocket C++
// engine from 551788e. No live audio, UI or USB dependencies.
#define main pocket_cli_main
#include "app/session.hpp"
#undef main
#include "p85.hpp"
#include <cassert>
#include <cstdio>

static void play(void *ctx, const p85::Event &e) {
  auto &session = *static_cast<Session *>(ctx);
  using K = p85::Kind;
  assert(e.kind != K::Refused);
  if (e.kind == K::Local || e.kind == K::Drum)
    session.event(3u << 24 | (16u + e.target) << 16 | e.pocketNote() << 8 | e.data2);
  if (e.kind == K::Sustain)
    session.event(3u << 24 | 24 << 16 | 64 << 8 | e.data2);
}

int main() {
  static Session session;
  static p85::Surface keyboard(48000, play, &session);
  unsigned long long at;
  char action;
  int a, b, c;
  auto read = [](auto &t, auto &op, auto &x, auto &y, auto &z) {
    return std::scanf("%llu %c %d %d %d", &t, &op, &x, &y, &z) == 5;
  };
  bool ready = read(at, action, a, b, c);
  int16_t block[384];
  for (unsigned frame = 0; frame < 48000 * 12; frame += 192) {
    while (ready && at <= frame) {
      switch (action) {
      case 'L':
        keyboard.latch(at, a);
        break;
      case 'A':
        keyboard.advance(at);
        break;
      case 'I':
        keyboard.input(at, a, b, c);
        break;
      case 'R':
        keyboard.reset(at);
        break;
      default:
        return 1;
      }
      ready = read(at, action, a, b, c);
    }
    if (!keyboard.advance(frame))
      return 2;
    session.render(block, nullptr);
    if (std::fwrite(block, sizeof block, 1, stdout) != 1)
      return 3;
  }
  return ready || keyboard.sounding();
}
