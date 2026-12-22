#include "player.hpp"
#include <cassert>
#include <cstdio>
using namespace mm164;
static Player p;
static Byte source[90000], image[100000], asset[80000];
int main() {
  assert(p.good());
  mm161::Builder bundle(source, sizeof source);
  for (auto file : {"Wood.wav", "Dusk.wav", "LICENSE.txt"}) {
    auto f = fopen(file, "rb");
    assert(f);
    unsigned n = fread(asset, 1, sizeof asset, f);
    assert(n && feof(f) && bundle.add(file, asset, n));
    fclose(f);
  }
  assert(bundle.add("liner.txt", "Crossing", 8));
  assert(p.project.open(source, bundle.finish()) == mm161::Status::ok);
  p85::Profile profile{};
  profile.device = 85;
  profile.lights = 1;
  profile.pedals = 0;
  profile.saved = 1;
  profile.presets[0] = profile.scene;
  assert(p.piano.attach(0, profile));
  assert(p.configure(1, 1, 4) == Status::ok);
  assert(p.configure(2, 0, 4) == Status::ok);
  assert(p.configure(10, 1, 1) == Status::ok);
  p.settings.slot[1].patch = *mm159::stock(Sound::Cascade);
  p.set.song.midi.wet[0] = 6;
  p.set.song.midi.source[0] = 1;
  p.set.song.midi.sink[2] = 2;
  for (int i = 0; i < 8; i++) {
    auto s = columns[i];
    auto &r = p.settings.slot[s - 1].patch;
    auto &strip = p.set.song.strip[i];
    strip.program = s == 10 ? 5 : s == 2 ? 3 : 0;
    strip.tone = r.colour;
    strip.pan = r.pan;
    strip.x = r.amount[0];
    strip.y = r.amount[1];
  }
  for (int k : {0, 2, 4, 6}) {
    auto vel = Byte(k == 0 ? 92 : 58);
    p.set.song.clip[0][0].steps[k] = {36, vel};
    assert(p.song.add({0, 0}, {k * mini::step, mini::step * 3 / 4, mini::Midi::note(36, vel)}));
  }
  auto n = p.save(mm161::Sink::bytes(image, sizeof image), 2);
  assert(n);
  auto f = fopen("Crossing.mmp", "wb");
  assert(f && fwrite(image, 1, n, f) == n && !fclose(f));
  printf("Crossing.mmp %u bytes\n", n);
}
