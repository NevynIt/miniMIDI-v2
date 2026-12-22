#include "learned.hpp"
#include "transport.hpp"
#include <cassert>
#include <cstdlib>

using namespace rehearsal;
static Band band;
static bool same(const Clip &a, const Clip &b) {
  return std::memcmp(&a, &b, sizeof a) == 0;
}

// Exercise the observer with R93's actual applied vs stale peer values.
// Graph IDs here are test data for the observer, never played as timbre.
static void r93() {
  FILE *in = std::fopen("build-r129/r93.csv", "r");
  assert(in);
  char line[1024];
  Motion m;
  m.edge(0);
  assert(m.learn(1));
  unsigned tested = 0;
  while (std::fgets(line, sizeof line, in)) {
    if (!std::strncmp(line, "case,", 5)) continue;
    char *f[15]{};
    char *next = line;
    for (auto &v : f) {
      v = next;
      next = std::strchr(v, ',');
      assert(next);
      *next++ = 0;
    }
    if (std::strcmp(f[1], "macro")) continue;
    int slot = std::atoi(f[2]);
    bool lost = !std::strcmp(f[0], "studio") && slot == 2199;
    bool race = !std::strcmp(f[0], "same-slot") && slot == 2201;
    bool fail = !std::strcmp(f[0], "failed") && slot == 2201;
    if (!lost && !race && !fail) continue;
    auto old = std::atoi(f[8]), actual = std::atoi(f[11]);
    assert(m.observed(1, Tone, old, actual) == lost);
    if (lost) assert(actual == 4 && std::atoi(f[13]) == 6 && !std::strcmp(f[7], "lost"));
    if (race) assert(!std::strcmp(f[6], "submitted") && old == actual);
    if (fail) assert(!std::strcmp(f[5], "rejected") && old == actual);
    ++tested;
  }
  std::fclose(in);
  assert(tested == 3 && m.draft().lane[Tone][0] == 4);
  std::puts("R93 applied 4 while peer saw 6. Same-slot no-op and rejected insert added nothing.");
}

static void units() {
  Clip bad = learned;
  bad.lane[Tone][3] = 132;
  Motion m;
  assert(!m.load(bad) && !m.load({}) && m.load(learned));
  Byte a = 0, b = 0;
  m.recall();
  m.edge(0);
  assert(m.apply(a, b) == 3 && a == 20 && b == 12);
  assert(!m.apply(a, b));
  m.edge(1);
  assert(!m.apply(a, b));
  m.edge(9);
  assert(m.apply(a, b) == 1 && a == 89 && b == 12); // no chasing Send
  m.edge(5);
  assert(m.apply(a, b) == 1 && a == 92 && b == 12);
  m.stop();
  m.edge(0);
  assert(!m.apply(a, b) && !m.owner() && !m.enabled() && a == 92 && b == 12);
  for (unsigned cut = 0; cut < steps; ++cut) {
    Motion take;
    assert(take.load(learned));
    take.recall();
    take.edge(0);
    assert(!take.learn(0) && take.learn(15) && !take.learn(16));
    for (unsigned i = 0; i <= cut; ++i) {
      if (i) take.edge(i);
      assert(!take.observed(14, Tone, 90, 62));
      assert(!take.observed(15, Tone, 2, 2));
      assert(!take.observed(15, Tone, 4, absent));
      assert(take.observed(15, Tone, 12, 0));
      assert(take.observed(15, Tone, 0, 127));
      assert(take.draft().lane[Tone][i] == 127);
      assert(!take.apply(a, b));
    }
    assert(!take.cancel(14) && take.cancel(15));
    assert(!take.observed(15, Send, 15, 37));
    take.edge(32);
    assert(take.revision() == 1 && same(take.saved(), learned));
  }
  // Missing clock edge and empty take do not replace the bank.
  m.stop();
  m.edge(0);
  assert(m.learn(15));
  assert(m.observed(15, Tone, 2, 4));
  m.edge(2);
  assert(!m.owner() && same(m.saved(), learned));
  m.stop();
  m.edge(0);
  assert(m.learn(15));
  for (unsigned i = 1; i <= 32; i++)
    assert(!m.edge(i));
  assert(!m.owner() && same(m.saved(), learned));
  std::puts("32 draft cuts, invalid clip, duplicate and stale edits, missing edge, empty draft, seek and "
            "Stop passed.");
}

static void fresh() {
  band.~Band();
  new (&band) Band();
}
struct Result {
  unsigned notes, hash, parts[7], attacked;
};
static int16_t pcm[2 * end];
static unsigned marker(const Band &b) {
  return b.held(0) ? b.held(0)->phase : 0;
}
static Result trial(Run run, const char *label) {
  fresh();
  auto &b = band;
  auto &r = b.rig;
  Result result{};
  const bool show = run == Run::Drop;
  const bool guest = run == Run::Guest;
  bool pending = show || run == Run::Cancel || guest;
  FILE *trace = show ? std::fopen("build-r129/trace.csv", "w") : nullptr;
  if (show) {
    assert(trace);
    std::fprintf(trace, "frame,section,step,phrase,tone,send,write_mask,auto_mask,reverse,draft,revision,"
                        "online,pedal,reed_held,attacks,midi_fnv,pcm_fnv\n");
  }
  unsigned sectionHash = 2166136261u;
  unsigned first = 0, second = 0;
  for (unsigned f = 0; f < end; f += 48) {
    auto before = marker(b);
    auto *v = b.held(0);
    if (guest && f == closeFrame) assert(b.held(2) && b.m.pedal[2]);
    if (f == closeFrame) assert(v && !v->down && b.m.pedal[0]);
    b.block(run);
    if (f == closeFrame) {
      assert(b.held(0) == v && v->phase == before + 48 * v->inc && b.m.pedal[0]);
      if (guest) assert(!b.held(2) && !b.m.pedal[2]);
      if (pending) {
        assert(!b.motion.owner() && b.reed.tone == 44 && b.reed.x == 106);
        assert(!b.turn(browser, 1, 7) && b.reed.tone == 44);
      }
    }
    if (f == 840000) assert(!b.held(0) && !b.m.pedal[0]);
    if (pending && f >= closeFrame && f < 816000) assert(b.reed.x == 106 && !b.touched);
    if (pending && f == 816000) assert(b.reed.x == 123 && b.touched == 2);
    if (pending && f >= handFrame && f < 6 * loop) assert(b.reed.tone == 44 && !(b.touched & 1));
    if (pending && f >= loop) assert(same(b.motion.saved(), learned));
    if (show && f == handFrame - 48) assert(b.reed.tone == 41);
    if (show && f == handFrame) assert(b.reed.tone == 44 && b.reed.x == 57 && b.touched == 2);
    if (show && f == 6 * loop) assert(b.reed.tone == 20 && b.touched == 3);
    if (show && f == loop) assert(b.captured == 35 && b.changed && b.motion.revision() == 1);
    if (show && f >= loop && f < 3 * loop && f % sixteenth == 0) {
      auto s = f / sixteenth % steps;
      if (f >= 2 * loop) s = 31 - s;
      auto tone = learned.lane[Tone][s], send = learned.lane[Send][s];
      assert(b.touched == ((tone != absent) + 2 * (send != absent)));
      if (tone != absent) assert(b.reed.tone == tone);
      if (send != absent) assert(b.reed.x == send);
    }
    assert(b.m.seq.head(2).slot == (f < loop ? 0 : 3));
    if (f == 0 || f == loop) {
      auto &reed = b.m.patch.block(b.m.to[2]);
      assert(reed.count && reed.events[0].attack());
      (f ? second : first) = reed.events[0].a;
    }
    if (show) std::memcpy(pcm + 2 * f, r.pcm, sizeof r.pcm);
    if (run == Run::Cancel) assert(!std::memcmp(pcm + 2 * f, r.pcm, sizeof r.pcm));
    if (run == Run::NoDraft && f >= 5 * loop) assert(!std::memcmp(pcm + 2 * f, r.pcm, sizeof r.pcm));
    for (auto x : r.pcm)
      sectionHash = (sectionHash ^ uint16_t(x)) * 16777619u;
    if ((f + 48) % loop == 0) {
      result.parts[f / loop] = sectionHash;
      sectionHash = 2166136261u;
    }
    if (show && (f % sixteenth == 0 || f == 32400 || f == 42480 || f == 42960 || f == closeFrame ||
                 f == handFrame - 48)) {
      std::fprintf(trace, "%u,%u,%u,%c,%u,%u,%u,%u,%d,%u,%u,%d,%d,%d,%u,%08x,%08x\n", f, f / loop + 1,
                   f / sixteenth % 32, 'A' + b.m.seq.head(2).slot, b.reed.tone, b.reed.x, b.touched,
                   b.motion.enabled(), b.motion.reversed(), b.motion.owner(), b.motion.revision(),
                   b.connected, b.m.pedal[0], !!b.held(0), r.attacks, b.noteHash, r.hash);
    }
  }
  assert(first == 62 && second == 69 && !b.m.drops && !b.m.patch.stats().dropped &&
         !b.m.seq.stats().overflow);
  assert(!b.m.seq.stats().late && !b.m.seq.stats().rejected && !r.player.rejected);
  assert(r.peak && r.peak < 32767 && !b.m.attacks.steals);
  assert(b.gates == b.releases);
  if (show) {
    std::fclose(trace);
    FILE *wave = std::fopen("build-r129/demo.pcm", "wb");
    assert(wave && std::fwrite(pcm, sizeof pcm, 1, wave) == 1 && !std::fclose(wave));
    assert(b.commits == 1 && !b.connected && b.motion.enabled() == 3);
  }
  if (run == Run::Complete) assert(b.commits == 2 && !same(b.motion.saved(), learned));
  result.hash = r.hash;
  result.notes = b.noteHash;
  result.attacked = r.attacks;
  std::printf("%-10s %3u attacks  %3u/%3u on/off  %3u writes  rev %u  peak %u  MIDI %08x  PCM %08x\n",
              label, r.attacks, b.gates, b.releases, b.writes, b.motion.revision(), r.peak, b.noteHash,
              r.hash);
  b.stop();
  assert(!b.motion.owner() && !b.motion.enabled() && !b.m.seq.transport().playing);
  for (auto x : r.pcm)
    assert(!x);
  for (auto &voice : b.m.voice)
    assert(!voice.down && !voice.held && !voice.level);
  return result;
}

static void panic() {
  fresh();
  while (band.rig.frame < closeFrame)
    band.block(Run::Guest);
  assert(band.motion.owner() && band.held(0) && band.held(2));
  band.stop(true);
  assert(!band.motion.owner() && !band.motion.enabled() && band.m.panic);
  band.rig.shift(93);
  for (int k = 0; k < 1000; ++k) {
    band.startBlock();
    band.audio();
    for (auto s : band.rig.pcm)
      assert(!s);
  }
  assert(!band.m.seq.transport().playing && !band.m.attacks.active());
  band.rig.tap(91);
  band.startBlock();
  band.audio();
  assert(band.m.seq.transport().playing && !band.motion.enabled() && !band.m.panic);
  band.stop();
}

int main() {
  std::printf("Clip %zu B, two banks and control state %zu B, 48 frames/block, 48 kHz, 120 BPM\n",
              sizeof(Clip), sizeof(Knobs));
  units();
  r93();
  auto ref = trial(Run::Drop, "disconnect");
  auto cancel = trial(Run::Cancel, "discard");
  auto original = trial(Run::NoDraft, "prior");
  auto full = trial(Run::Complete, "finished");
  auto straight = trial(Run::Straight, "forward");
  auto dry = trial(Run::Dry, "no motion");
  auto guest = trial(Run::Guest, "two hosts");
  for (auto run : {cancel, original, full, straight, dry})
    assert(ref.notes == run.notes && run.attacked == ref.attacked);
  assert(ref.hash == cancel.hash && ref.hash != original.hash && ref.hash != full.hash);
  assert(ref.parts[1] == straight.parts[1] && ref.parts[2] != straight.parts[2]);
  assert(ref.parts[1] != dry.parts[1] && guest.attacked == ref.attacked + 1);
  panic();
  std::puts("A starts D4, D starts A4. Interrupted edit equals explicit discard. Both detached passes "
            "match the previous clip sample for sample.");
  std::puts("Two hosts release the guest on session loss and the local Reed on pedal up. Panic held zero "
            "for 48000 frames through SHOW.");
}
