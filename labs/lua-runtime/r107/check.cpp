#include "rig.hpp"
#include <cassert>
#include <cstdlib>
using namespace test;
using namespace r107;

static Rig r;
static int16_t reference[2 * stop];
static int16_t stockPcm[2 * stop];
static bool voice(int src, bool down, bool held) {
  for (auto &v : r.m.voice)
    if (v.tr == 2 && v.key == 62 && v.src == src && v.down == down && v.held == held) return true;
  return false;
}

static void checkSilence() {
  auto &m = r.m;
  assert(!m.seq.transport().playing && !m.queued && !m.attacks.active());
  for (auto &v : m.voice)
    assert(!v.down && !v.held && !v.level);
  for (bool pedal : m.pedal)
    assert(!pedal);
  for (auto x : r.pcm)
    assert(!x);
}

static unsigned concert(Mode mode, bool flash = true, bool roundtrip = false) {
  r.~Rig();
  new (&r) Rig(flash);
  auto &m = r.m;
  auto &p = r.p;
  auto &player = r.player;
  assert(player.bank == flash);
  auto stock = m.song;
  if (mode != Stock || roundtrip) {
    r.choose(true);
    assert(player.sets.active == Set::Afterglow && m.song.tempo == 120);
    assert(!p.hasNotes(2, 1) && !p.hasNotes(0, 2) && !p.hasNotes(1, 2));
    assert(m.song.hits(0, 1, 4).count == 3);
    for (int t = 0; t < 8; ++t)
      assert(!p.hasNotes(t, 4));
    if (roundtrip) {
      r.choose(false);
      assert(player.sets.active == Set::Stock);
      assert(!memcmp(&stock, &m.song, sizeof stock));
    }
  }
  r.play(mode);
  assert(m.seq.transport().playing && m.seq.transport().milliBpm == 120000);
  assert(player.showing == (mode == Show || mode == Stock));
  bool trace = mode == Show && flash;
  const char *wave = !flash          ? "build-r107/synth.pcm"
                     : trace         ? "build-r107/show.pcm"
                     : mode == Blank ? "build-r107/blank.pcm"
                                     : nullptr;
  auto *raw = wave ? std::fopen(wave, "wb") : nullptr;
  assert(!wave || raw);
  if (trace) puts("frame,scene,track,step,layer,key,velocity");
  unsigned releases = 0, gates = 0;
  for (unsigned f = 0; f < stop; f += 48) {
    r.render();
    if (raw) assert(std::fwrite(r.pcm, sizeof r.pcm, 1, raw) == 1);
    if (trace) memcpy(reference + 2 * f, r.pcm, sizeof r.pcm);
    if (mode == Hand) assert(!memcmp(reference + 2 * f, r.pcm, sizeof r.pcm));
    if (mode == Stock) assert(!memcmp(stockPcm + 2 * f, r.pcm, sizeof r.pcm));
    assert(m.seq.transport().playing && !m.panic && !m.drops && !m.patch.stats().dropped);
    for (int t = 0; t < 8; ++t) {
      auto &b = m.patch.block(m.to[t]);
      int layer = 0;
      for (int j = 0; j < b.count; ++j) {
        auto e = b.events[j];
        if (t && e.release()) ++releases;
        if (!e.attack()) continue;
        if (t) ++gates;
        if (mode == Stock) continue;
        bool live = e.origin == m.from[0];
        assert(!e.offset && f % step == 0);
        assert(live || e.origin == m.from[t + 4]);
        char row[] = {char('A' + m.seq.head(t).slot), 0};
        if (trace)
          printf("%u,%s,%d,%u,%d,%u,%u\n", f, live ? "live" : row, t, (f / step) % 32, layer++, e.a, e.b);
      }
    }
    if (mode == Stock) continue;
    if (f == 144000) assert(m.seq.head(2).pending == mini::none && m.seq.head(1).pending == 1);
    if (f == 192000) {
      assert(m.seq.head(2).slot == 0 && m.seq.head(2).lap == 1);
      assert(m.seq.head(0).slot == 1 && m.seq.head(1).slot == 1);
      assert(voice(0, true, true) && voice(6, true, true));
    }
    if (f == 198000) assert(voice(0, true, true) && voice(6, false, false));
    if (f == 204000) assert(m.pedal[0] && voice(0, false, true));
    if (f == 228000) assert(!m.pedal[0] && voice(0, false, false));
    if (f == 312000) assert(m.seq.head(0).pending == mini::none && m.seq.head(1).pending == mini::none);
    if (f == 342000 && mode != Blank)
      for (int t : {0, 1})
        assert(m.seq.head(t).pending == mini::halt);
    if (f >= 384000 && f < 576000)
      for (int t : {0, 1})
        assert(m.seq.head(t).enabled == (mode == Blank));
    if (f == 576000)
      for (int t : {0, 1})
        assert(m.seq.head(t).enabled && m.seq.head(t).slot == 3 && m.patch.block(m.to[t]).count);
  }
  if (raw) assert(!std::fclose(raw));
  const unsigned hash = r.hash;
  assert(gates == releases && r.peak && r.peak < 32767);
  assert(!player.rejected && !player.conflicts && !m.drops && !m.patch.stats().dropped);
  const auto &stats = m.seq.stats();
  assert(!stats.late && !stats.overflow && !stats.rejected);
  assert(!m.patch.stats().overruns && !m.patch.stats().stale);
  assert(r.gap == (mode == Blank ? 38u : 0u));
  if (mode == Show || mode == Hand) {
    assert(r.attacks == 151 && gates == 72 && !m.attacks.steals);
    assert(m.attacks.hits[1] == (flash ? 109u : 0u));
  }
  fprintf(stderr,
          "%s %s%s  %u attacks  %u melodic pairs  %u break Kit/Bass  %u flash  %u steals  peak %u  max "
          "gates %u  PCM %08x\n",
          mode == Stock   ? "Stock"
          : mode == Blank ? "Blank"
          : mode == Hand  ? "Hand"
                          : "Afterglow",
          flash ? "ROM" : "synth", roundtrip ? " after switch" : "", r.attacks, gates, r.gap,
          m.attacks.hits[1], m.attacks.steals, r.peak, r.voices, hash);
  for (int i = 0; i < 1000; ++i) {
    r.render();
    checkSilence();
  }
  assert(!player.showing);
  r.shift(81);
  r.render();
  assert(m.panic && !r.sink.armed());
  checkSilence();
  return hash;
}

// Keep a single player alive while repeating the score and changing songs.
static void repeatShows() {
  r.~Rig();
  new (&r) Rig();
  auto stock = r.m.song;
  unsigned completed = 0;
  for (Mode run : {Show, Show, Stock, Show}) {
    if (completed != 1) r.choose(run == Show);
    if (run == Stock) assert(!memcmp(&stock, &r.m.song, sizeof stock));
    r.play(run);
    unsigned before = r.attacks;
    for (unsigned f = 0; f < stop; f += 48) {
      r.render();
      auto *pcm = run == Stock ? stockPcm : reference;
      assert(!memcmp(pcm + 2 * f, r.pcm, sizeof r.pcm));
    }
    assert(r.attacks - before == (run == Stock ? 155u : 151u));
    r.render();
    checkSilence();
    assert(r.player.completed == ++completed && !r.m.drops);
  }
  fprintf(
      stderr,
      "One player, four full shows, Afterglow twice then Stock then Afterglow, every sample matched.\n");
}

static void guards() {
  r.~Rig();
  new (&r) Rig();
  auto &m = r.m;
  auto &sets = r.player.sets;
  auto change = [&]() { return sets.select(r.p, Set::Afterglow); };
  m.song.strip[2].tone = 107;
  m.song.clip[4][4].steps[11] = {72, 89};
  auto edited = m.song;
  m.armed = 1;
  assert(!change());
  m.armed = 0;
  m.recording = true;
  assert(!change());
  m.recording = false;
  r.send(0, 144, 62, 85);
  assert(!change());
  r.render();
  assert(!change());
  r.send(0, 128, 62, 0);
  r.render();
  r.send(0, 176, 64, 127);
  r.render();
  assert(!change());
  r.send(0, 176, 64, 0);
  r.render();
  r.tap(91);
  assert(!change());
  r.tap(91);
  assert(m.seq.transport().paused && !change());
  r.tap(81);
  assert(change());
  assert(m.song.strip[2].tone == 74);
  m.song.strip[2].tone = 61;
  r.choose(false);
  assert(!memcmp(&edited, &m.song, sizeof edited));
  r.choose(true);
  assert(m.song.strip[2].tone == 61);
  r.play(Show);
  while (r.frame < 192096)
    r.render();
  assert(voice(0, true, true));
  r.shift(81);
  r.render();
  assert(m.panic && !r.player.showing && !sets.select(r.p, Set::Stock));
  r.shift(93);
  r.render();
  checkSilence();
  assert(m.panic && !r.sink.armed());
  r.tap(91);
  r.render();
  assert(!m.panic && m.seq.transport().playing);
  r.tap(81);
  r.render();
  checkSilence();
}
int main() {
  fprintf(stderr, "%u rows, %zu bytes of hits, %zu bytes per selector, 48 kHz stereo, 48 frames/block\n",
          count, sizeof hits, sizeof(Selector));
  FILE *in = std::fopen("build-r107/stock.pcm", "rb");
  assert(in && std::fread(stockPcm, sizeof stockPcm, 1, in) == 1 && std::fgetc(in) == EOF);
  std::fclose(in);
  auto h = concert(Show);
  assert(concert(Hand) == h);
  assert(concert(Blank) != h);
  assert(concert(Show, false) != h);
  auto s = concert(Stock);
  assert(concert(Stock, true, true) == s && s != h);
  fprintf(stderr, "768000 stereo frames exact for hand vs SHOW and unmodified stock vs stock before and "
                  "after the round trip.\n");
  repeatShows();
  guards();
  fprintf(stderr, "Both edited songs survived. Busy, paused, held, pending, recording, armed and Panic "
                  "guards passed. Silent Stop and fresh Play verified.\n");
}
