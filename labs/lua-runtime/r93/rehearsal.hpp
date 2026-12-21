#pragma once
#include "route.hpp"

namespace routing {
struct Event {
  unsigned slot;
  bool inFlight;
  r48::Packet data;
};
#include "tape.inc"
constexpr unsigned trigger = 2197;
constexpr Edit audition[] = {{0, Cue, Cue}, {128, Link, Link}, {256, Cue, 0}};

// Record only changes that the engine actually published. Unchanged writes
// and rejected drafts cannot accidentally become part of a take.
inline bool teach(Rack &rack, Recorder &record, Edit edit, unsigned slot, bool fault = false) {
  auto status = rack.apply(edit, fault);
  if (!rack.begin(slot) || !rack.render() || !rack.aligned()) return false;
  auto applied = rack.read();
  if (status == Status::Submitted) record.applied(slot * period, edit.mask, applied.graph);
  return status != Status::Rejected && !record.full;
}
inline Bank learn(Rack &rack) {
  Recorder recorder;
  if (!rack.begin(0) || !rack.render()) __builtin_trap();
  for (auto edit : audition)
    if (!teach(rack, recorder, edit, 1 + edit.frame / period)) __builtin_trap();
  return {{capture(rack.read()), recorder.take}};
}
struct Scenario {
  const char *name;
  Edit studio{}; // single peer transaction at a chosen frame
  unsigned slot = 2199;
  bool muteBed = false, loseReply = false, fail = false, retry = false, stale = false;
  unsigned press = trigger;
};
constexpr Scenario scenarios[]{
    {"clean"},
    {"bed-first", {}, 2199, true},
    {"studio", {0, Main | Cue, Cue}, 2199, true, true},
    {"same-slot", {0, Link, 0}, 2201},
    {"failed", {}, 2199, false, false, true},
    {"retry", {}, 2199, false, false, true, true},
    {"stale", {}, 2199, false, false, false, false, true, 2197},
};
struct Tick {
  unsigned slot;
  bool press = false;
  Status pad = Status::Idle, studio = Status::Idle;
  const char *reply = "online";
  Readback before{}, applied{}, peer{};
  unsigned requested = 0, gates = 0, down = 0, generation = 0, attacks = 0, releases = 0, stales = 0,
           duplicates = 0;
  unsigned rejected = 0, routed = 0, mainPeak = 0, cuePeak = 0, dryPeak = 0;
  int driveFirst = 0, dryFirst = 0, mainFirst = 0;
};
inline unsigned peak(const patchbay::AudioValue *x) {
  unsigned p = 0;
  for (unsigned i = 0; i < period; i++) {
    auto absolute = unsigned(x[i] < 0 ? -x[i] : x[i]);
    if (absolute > p) p = absolute;
  }
  return p;
}
struct Replay {
  Readback peer{};
  unsigned retryAt = 0;
  bool tick(Rack &rack, const Bank &bank, unsigned pad, const Scenario &test, Tick &r) {
    auto slot = r.slot;
    if (slot < first || slot >= limit || pad > 1) return false;
    r.before = rack.read();
    r.press = slot == test.press || (test.retry && slot == retryAt);
    if (r.press) {
      unsigned note = snapshot + pad;
      if (rack.panel(note, 110, slot * period, bank) != Status::Submitted) return false;
      rack.panel(note, 0, slot * period, bank);
    }
    r.pad = rack.due(slot * period, test.fail && !retryAt);
    if (r.pad == Status::Rejected) retryAt = slot < 2203 ? 2203 : slot + 1;
    if (test.muteBed && slot == 2191) r.studio = rack.apply({0, Bed, 0});
    if (test.studio.mask && slot == test.slot) r.studio = rack.apply(test.studio);
    r.requested = rack.requested();
    auto old = rack.read();
    if (old.graph != r.before.graph || old.revision != r.before.revision) return false;
    patchbay::AudioValue backing[period];
    for (unsigned i = 0; i < period; i++)
      backing[i] = bed[slot - first][i];
    if (!rack.begin(slot, backing) || !rack.aligned()) return false;
    r.applied = rack.read();
    if (r.applied.graph != r.requested) return false;
    if (test.loseReply && slot == test.slot)
      r.reply = "lost";
    else {
      peer = r.applied;
      if (test.loseReply && slot == test.slot + 1) r.reply = "read";
    }
    r.peer = peer;
    for (auto &e : tape) {
      if (e.slot != slot || (e.inFlight && !test.stale)) continue;
      if (!rack.send(e.data, e.inFlight)) return false;
    }
    if (!rack.render()) return false;
    auto &b = rack.link();
    r.gates = b.gates();
    r.down = b.gates(true);
    r.generation = b.owners().ports[0].generation;
    r.attacks = b.attacks;
    r.releases = b.releases;
    r.stales = b.stales;
    r.duplicates = b.duplicates;
    r.rejected = rack.stats().rejected;
    r.routed = b.count();
    r.mainPeak = peak(rack.mainPCM());
    r.cuePeak = peak(rack.cuePCM());
    r.dryPeak = peak(rack.dryPCM());
    r.driveFirst = rack.drivePCM()[0];
    r.dryFirst = rack.dryPCM()[0];
    r.mainFirst = rack.mainPCM()[0];
    return true;
  }
};
} // namespace routing
