#include "commands.hpp"
#include <cassert>
using namespace quartet;
static Leader a;
static Side<r119::Bravo> b;
static Side<r119::Charlie> c;
static Wire w[3][Hop];
static U tick, due, jobs;
static char reply[320];
static Stereo pcm[2000];
static U bootD = 616, absent = 0;
extern "C" const char *control(const char *line) {
  return command(a, line, reply, sizeof reply);
}
extern "C" void start() {
  tick = due = jobs = absent = 0;
  bootD = 616;
  rt::Boots boots{{301, 402, 517, 0}};
  static U run = 41;
  ++run;
  a.begin(run, boots);
  b.begin(run, boots);
  c.begin(run, boots);
  for (U k = 0; k < Hop; k++) {
    a.prime(k, w[0][k]);
    b.prime(k, w[1][k]);
    c.prime(k, w[2][k]);
  }
}
extern "C" const Stereo *advance(unsigned blocks) {
  if (blocks > 2000 || tick + blocks > 120000)
    return nullptr;
  for (unsigned i = 0; i < blocks; i++) {
    if (a.gate.muted()) {
      pcm[i] = {};
      continue;
    }
    U k = tick++, slot = k % Hop;
    Wire *wa = &w[0][slot], *wb = &w[1][slot], *wc = &w[2][slot];
    Wire tx[3]{};
    if (absent == 4)
      wc = nullptr;
    b.step(k, wa, wb, wc, tx[1]);
    if (absent != 4)
      c.step(k, wa, wb, wc, tx[2]);
    a.step(k, wa, wb, wc, tx[0]);
    for (unsigned j = 0; j < 3; j++)
      w[j][slot] = tx[j];
    if (a.pending && k == due) {
      ++jobs;
      a.complete(delta(a.mail, bootD));
    }
    if (a.nextMail())
      due = k + 14;
    pcm[i] = a.monitor;
  }
  return pcm;
}
#if !defined(__EMSCRIPTEN__) && !defined(HOST)
static void trace() {
  printf("%s B=%u C=%u D=%u\n", control("state"), b.work, c.work, jobs);
}
static unsigned energy(const Stereo &x) {
  unsigned v = 0;
  for (auto y : x.pcm)
    v += y < 0 ? -y : y;
  return v;
}
int main() {
  start();
  advance(40);
  assert(a.boots.id[3] == bootD);
  puts(control("edit 1 1 2 0"));
  advance(500);
  trace();
  assert(a.held == 3 && a.rack.read().eligible == 2 && a.peak[2]);
  puts(control("edit 2 2 14 1"));
  advance(95);
  trace();
  assert(a.rack.read().appliedAt == 635 && a.mixRack.read().revision == 2 &&
         !c.active.parts);
  assert(b.endpoint.worker.strikes == 3);
  advance(800);
  trace();
  assert(a.held == 3 && a.rack.read().eligible == 14 && c.active.room == 1 &&
         a.peak[3]);
  advance(1700);
  trace();
  assert(a.peak[4] && b.endpoint.worker.strikes == 3);
  assert(!strcmp(control("edit 3 2 0 0"), "stale"));
  trace();
  control("cut 4");
  control("edit 4 3 14 0");
  advance(150);
  trace();
  assert(a.rack.read().result == Code::missing && a.rack.read().revision == 3);
  assert(!energy(a.out.charlie) && energy(a.out.dry));
  control("dry");
  advance(300);
  assert(!memcmp(&a.monitor, &a.out.dry, sizeof(Stereo)));
  trace();
  control("cut 0");
  control("mix");
  control("edit 5 3 6 0");
  advance(1000);
  trace();
  assert(a.rack.read().revision == 4 && a.rack.read().eligible == 6 && !a.bad &&
         !b.bad && !c.bad);
  control("panic");
  advance(10);
  assert(!energy(a.monitor));
  // Compare the entire dry stream with a separate run. Remove C from
  // the simulator altogether, including its callback and all receive lanes.
  static Stereo ref[8000];
  start();
  for (auto &block : ref) {
    advance(1);
    block = a.out.dry;
  }
  start();
  U frozen = 0;
  const auto prior = b.endpoint.worker.strikes;
  for (U k = 0; k < 8000; k++) {
    if (k == 50)
      control("edit 1 1 14 0");
    if (k == 600)
      control("edit 2 2 14 1");
    if (k == 1800) {
      absent = 4;
      frozen = c.work;
    }
    if (k == 1900)
      control("edit 3 3 14 0");
    if (k == 2100)
      control("dry");
    if (k == 2300) {
      absent = 0;
      control("mix");
    }
    if (k == 2450)
      control("edit 4 3 14 0");
    if (k == 3000)
      ++bootD;
    if (k == 3700)
      control("edit 5 4 14 1");
    advance(1);
    assert(!memcmp(&ref[k], &a.out.dry, sizeof(Stereo)));
    if (k == 1200)
      assert(c.active.room == 1 && a.held == 3 &&
             b.endpoint.worker.strikes == prior + 3);
    if (k >= 1800 && k < 2300)
      assert(!energy(a.out.charlie) && c.work == frozen);
    if (k == 2050)
      assert(a.rack.read().result == Code::missing && a.rack.read().fault == 4);
    if (k >= 2100 && k < 2300)
      assert(!memcmp(&a.monitor, &ref[k], sizeof(Stereo)));
    if (k == 2900)
      assert(a.rack.read().revision == 4 && energy(a.out.charlie));
    if (k == 3500)
      assert(a.client.boot == 617 && !(a.rack.read().eligible & 8));
    if (k == 4200)
      assert(a.rack.read().revision == 5 && a.rack.read().eligible == 14);
    if (k >= 4000 && k < 6000)
      assert(!energy(a.haloAudio));
  }
  assert(!a.bad && !a.clips && !a.music.drops && a.answers >= 2 &&
         a.song.count == 4);
  puts("384000 stereo dry frames exact, C absent 500 blocks, 200 dry-only, "
       "held room change, D generation 616 -> 617, stale bar skipped, fresh "
       "4-note Halo passed");
  for (unsigned i = 0; i < 384; i++) {
    auto packet = proposal(a.cue);
    reinterpret_cast<Byte *>(&packet)[i / 8] ^= 1 << (i % 8);
    rt::Vote v{};
    assert(!voted(delta(packet, bootD), v));
  }
  puts("384 damaged D cue bits rejected");
  start();
  advance(40);
  control("edit 5 1 14 0"); // reuse previous take's last id
  advance(200);
  assert(a.rack.read().revision == 2 && a.rack.read().got == 15);
  start();
  for (int i = 0; i < 8; ++i)
    advance(2000);
  assert(!a.bad && a.hash == a.dryHash && a.dryHash == 0x8c297529u);
  puts("PASS");
}
#endif
