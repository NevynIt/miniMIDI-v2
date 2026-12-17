// Same score, command grammar, percussion and Fixed16 renderer as the Pico.
#include "engine.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>

namespace {
unsigned emitted = 0;
static void deliver(void *, const mini::Output &o) {
  assert(o.port != mini::Port::Cue);
  ++emitted;
}
train::Engine engine({nullptr, deliver});
auto &music = engine.music;
char reply[1024];
void command(const char *text) {
  music.dispatch(text, reply, sizeof reply);
  assert(!std::strcmp(reply, "OK"));
}
} // namespace
int main(int argc, char **) {
  if (argc > 1) {
    music.load(1, true);
    char line[768];
    while (std::fgets(line, sizeof line, stdin)) {
      line[std::strcspn(line, "\r\n")] = 0;
      unsigned ticks;
      if (std::sscanf(line, "tick %u", &ticks) == 1) {
        while (ticks >= 48) {
          engine.tick();
          if (engine.ready()) {
            train::Stereo block[64];
            engine.render(block);
          }
          ticks -= 48;
        }
        std::puts("OK");
      } else {
        if (!std::strcmp(line, "status"))
          music.status(reply, sizeof reply, 0, 0, 0, 0, 0, 0);
        else
          music.dispatch(line, reply, sizeof reply);
        std::puts(reply);
      }
      std::fflush(stdout);
    }
    return 0;
  }
  auto f = std::fopen("build/night-train.s16", "wb");
  assert(f);
  music.load(1, true);
  unsigned peak = 0, clips = 0, seen = 0, frames = 0;
  unsigned regionEnergy[16]{};
  const unsigned length = mini::hz * 60u * 4u * 16u / 112u;
  while (frames < length) {
    while (!engine.ready())
      engine.tick();
    const auto t = music.seq.transport();
    unsigned bar = unsigned(t.position / mini::bar) % 16;
    const auto h = music.seq.head(0);
    if (bar == 0) assert(!music.seq.head(1).enabled);
    if (bar == 2) assert(music.seq.head(1).enabled);
    if (bar == 4 && h.slot == 1) seen |= 1;
    if (bar == 7 && h.slot == 2) seen |= 2;
    if (bar == 8 && !h.enabled) seen |= 4;
    if (bar == 10 && h.enabled) seen |= 8;
    train::Stereo block[64];
    engine.render(block);
    for (auto sm : block) {
      for (int v : {int(sm.left), int(sm.right)}) {
        peak = std::max(peak, unsigned(std::abs(v)));
        clips += std::abs(v) >= 32767;
        regionEnergy[bar] += unsigned(std::abs(v)) / 16;
      }
    }
    assert(std::fwrite(block, sizeof block, 1, f) == 1);
    frames += 64;
  }
  std::fclose(f);
  assert(!engine.overflow && peak > 4096 && seen == 15);
  for (unsigned n : regionEnergy)
    assert(n > 300000);
  assert(!music.seq.stats().overflow && !music.seq.stats().rejected && !clips);
  std::printf("Night Train: %u frames, %u events, peak %u, %u clipped. All 16 bars audible.\n", frames,
              emitted, peak, clips);
  for (unsigned n = 0; n < 100; n++)
    music.tick();
  assert(music.seq.head(0).enabled && !music.seq.head(1).enabled);
  for (auto line : {"take 2", "capture 9", "score launch 9 2", "score chain 0"}) {
    music.dispatch(line, reply, sizeof reply);
    assert(!std::strcmp(reply, "ERR") && music.automatic);
  }
  command("manual");
  assert(!music.automatic && !music.seq.pending());
  command("scene 1");
  command("score one");
  music.tick();
  assert(music.seq.head(0).slot == 1);
  command("take 6");
  command("key 1 62 100");
  for (int n = 0; n < 120; n++)
    music.tick();
  command("key 1 62 0");
  command("take 0");
  assert(music.seq.passes() == 1);
  command("undo 6");
  assert(!music.seq.passes());
  command("mute 2 1");
  command("mix 5 35 41");
  assert(music.seq.mix(1).mute && music.seq.mix(4).transpose == 11);
  command("tempo 150");
  command("arp 6");
  command("key 1 65 100");
  music.tick();
  command("key 1 65 0");
  command("score stop");
  assert(!music.seq.transport().playing);
  command("song 5");
  command("start");
  assert(music.seq.pattern({4, 0}).length == 7 * mini::beat);
  command("panic");
  assert(!music.seq.voices() && !music.seq.scheduled());
  std::puts("Standalone takeover, scene, overdub, undo, mute, tempo, arp and reset passed");
}
