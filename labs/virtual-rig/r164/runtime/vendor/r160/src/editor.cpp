#include "internal.hpp"
#include <new>
namespace mini {
using namespace detail;
Midi Midi::note(int key, int v, int ch, int source) {
  if (unsigned(key) > 127 || unsigned(v) > 127 || unsigned(ch) > 15 || unsigned(source) > 255)
    return {};
  return {uint8_t((v ? 0x90 : 0x80) | ch), uint8_t(key), uint8_t(v), uint8_t(source)};
}
Midi Midi::cc(int n, int v, int ch, int source) {
  if (unsigned(n) > 127 || unsigned(v) > 127 || unsigned(ch) > 15 || unsigned(source) > 255) return {};
  return {uint8_t(176 | ch), uint8_t(n), uint8_t(v), uint8_t(source)};
}
Sequencer::Sequencer(Sink sink) : out_(sink) {
  reset();
}
void Sequencer::reset(uint32_t seed) {
  new (&d) State{};
  d.seed = seed;
  for (int s = 0; s < slots; s++)
    for (auto &part : d.scenes[s].slots)
      part = s;
}
Id Sequencer::id() {
  if (!++d.serial) ++d.serial;
  return d.serial;
}
Result Sequencer::report(Status status, Id key) {
  if (status == Status::Cancelled) ++d.stats.cancelled;
  if (status > Status::Cancelled) ++d.stats.rejected;
  Result r{status, key};
  if (out_.notify) out_.notify(out_.context, {d.now, r});
  return r;
}
Transport Sequencer::transport() const {
  return {d.now, d.position / unit, d.rate, d.running, d.paused, d.sync,
          d.rec, d.freeTake,        d.seed, d.run};
}
Playhead Sequencer::head(int tr) const {
  Playhead h{};
  h.slot = h.pending = none;
  if (!valid(tr)) return h;
  const auto &t = d.track[tr];
  h.slot = t.slot;
  h.enabled = t.enabled;
  h.position = t.pos / unit;
  h.lap = t.lap;
  h.count = t.count;
  h.index = t.index;
  for (int i = 0; i < t.count; ++i)
    h.chain[i] = t.chain[i];
  for (int i = 0; i < d.pendingCount; i++) {
    const auto &r = d.pending[i].request;
    if (r.target.track == tr && (r.op == Op::Launch || r.op == Op::Sync || r.op == Op::StopTrack))
      h.pending = r.op == Op::StopTrack ? halt : r.target.slot;
  }
  return h;
}
bool Sequencer::row(int i, Row &r) const {
  if (i < 0 || i >= d.used) return false;
  auto &a = d.items[i];
  r = {a.id,
       {a.track, a.slot},
       {a.at, a.gate, a.midi, a.chance, a.repeats, a.every},
       a.passIndex ? d.passes[a.passIndex - 1].id : 0};
  return true;
}
bool Sequencer::pass(int i, Pass &p) const {
  if (i < 0 || i >= d.passCount) return false;
  p = d.passes[i];
  return true;
}
bool Sequencer::pending(int i, Pending &p) const {
  if (i < 0 || i >= d.pendingCount) return false;
  p = d.pending[i];
  return true;
}
bool Sequencer::voice(int i, Voice &v) const {
  if (i < 0 || i >= d.voiceCount) return false;
  v = d.voices[i].voice;
  return true;
}
bool Sequencer::scheduled(int i, Scheduled &s) const {
  if (i < 0 || i >= d.queueCount) return false;
  auto &a = d.queue[i];
  s = {(a.due - d.clock) / unit, a.midi, a.track, a.port, a.id};
  return true;
}
Result Sequencer::scene(int s, const Scene &data) {
  if (unsigned(s) >= slots) return bad();
  for (int x : data.slots)
    if (x < halt || x >= slots) return bad();
  d.scenes[s] = data;
  return {};
}
Scene Sequencer::scene(int s) const {
  return unsigned(s) < slots ? d.scenes[s] : Scene{};
}
Result Sequencer::chain(int tr, const int *list, int n) {
  if (!valid(tr) || n < 0 || n > maxChain || (n && !list)) return bad();
  for (int i = 0; i < n; ++i)
    if (unsigned(list[i]) >= slots) return bad();
  auto &t = d.track[tr];
  if (n) launch(tr, list[0]);
  t.count = n;
  t.index = 0;
  for (int i = 0; i < n; i++)
    t.chain[i] = list[i];
  return {};
}
Result Sequencer::mix(int tr, const Mix &m) {
  if (!valid(tr) || m.transpose < -127 || m.transpose > 127 || m.velocity < 1 || m.velocity > 200 ||
      m.speed < -1 || m.speed > 1 || m.swing < 0 || m.swing > 95 || m.echoes < 0 || m.echoes > 8 ||
      m.delay < 1 || m.delay > bar * 4 || m.direction > Direction::Pendulum)
    return bad();
  auto &t = d.track[tr];
  if (t.mix.transpose != m.transpose || (!t.mix.mute && m.mute)) releaseRaw(tr);
  if (!t.mix.solo && m.solo)
    for (int j = 0; j < tracks; j++)
      if (j != tr && !d.track[j].mix.solo) releaseRaw(j);
  if (m.speed != t.mix.speed) t.remainder = 0;
  t.mix = m;
  t.dirty = true;
  return {};
}
Mix Sequencer::mix(int t) const {
  return valid(t) ? d.track[t].mix : Mix{};
}
Pattern Sequencer::pattern(Target t) const {
  return valid(t) ? d.patterns[t.track][t.slot] : Pattern{};
}
Result Sequencer::pattern(Target a, const Pattern &p) {
  if (!valid(a) || p.length < beat / 64 || p.length > maxLength || unsigned(p.curve.cc) > 127 ||
      unsigned(p.curve.channel) > 15 || p.freeFrames > Frame(maxLength / 100) ||
      (p.freeFrames && p.freeFrames < 500))
    return bad();
  for (auto v : p.curve.values)
    if (v > 127) return bad();
  if (p.freeFrames &&
      (period(p) / Time(p.freeFrames) < 1000 || period(p) / Time(p.freeFrames) > 1000000))
    return bad();
  auto &t = d.track[a.track];
  if (t.slot == a.slot) {
    if (p.length != pattern(a).length || p.freeFrames != pattern(a).freeFrames) {
      t.remainder = 0;
      releaseRaw(a.track);
      t.pos %= period(p);
      t.prev = t.pos - 1;
    }
    t.dirty = true;
  }
  d.patterns[a.track][a.slot] = p;
  return {};
}
Result Sequencer::insert(Target a, const Event &e, Id pass, uint32_t first) {
  if (!valid(a) || !validEvent(e)) return bad();
  if (d.used == maxRows) return full();
  uint16_t pi = 0;
  if (pass) {
    int i = d.passCount;
    while (i && d.passes[i - 1].id != pass)
      --i;
    if (!i) return bad();
    pi = uint16_t(i);
  }
  Id rid = id();
  d.items[d.used++] = {rid,
                       uint32_t(e.at),
                       uint32_t(e.gate),
                       e.midi,
                       first,
                       pi,
                       uint8_t(a.track),
                       uint8_t(a.slot),
                       uint8_t(e.chance),
                       uint8_t(e.repeats),
                       uint8_t(e.every)};
  linkRow(d, d.used - 1);
  d.stats.peakRows = std::max(d.stats.peakRows, uint32_t(d.used));
  d.track[a.track].dirty = true;
  return {Status::Applied, rid};
}
Result Sequencer::add(Target t, const Event &e) {
  return insert(t, e);
}
Result Sequencer::update(Id key, const Event &e) {
  if (!validEvent(e)) return bad();
  for (int i = 0; i < d.used; i++)
    if (d.items[i].id == key) {
      auto &a = d.items[i];
      a.at = e.at;
      a.gate = e.gate;
      a.midi = e.midi;
      a.chance = e.chance;
      a.repeats = e.repeats;
      a.every = e.every;
      d.track[a.track].dirty = true;
      return {Status::Applied, key};
    }
  return bad();
}
void Sequencer::eraseIndex(int i) {
  // Keep insertion order even for simultaneous recorded messages.
  d.track[d.items[i].track].dirty = true;
  --d.used;
  for (; i < d.used; i++)
    d.items[i] = d.items[i + 1];
  // A compacted array can move a different track's cached next event.
  reindex(d);
}
Result Sequencer::erase(Id key) {
  for (int i = 0; i < d.used; i++)
    if (d.items[i].id == key) {
      eraseIndex(i);
      return {Status::Applied, key};
    }
  return bad();
}
void Sequencer::prune(Target x) {
  // Call after clearing a pattern. Other patterns keep their public pass IDs.
  uint16_t map[maxPasses + 1]{};
  int n = 0;
  for (int i = 0; i < d.passCount; i++)
    if (!same(x, d.passes[i].target)) {
      d.passes[n++] = d.passes[i];
      map[i + 1] = uint16_t(n);
    }
  d.passCount = n;
  int w = 0;
  for (int i = 0; i < d.used; i++)
    if (!at(d.items[i], x)) {
      auto a = d.items[i];
      a.passIndex = map[a.passIndex];
      d.items[w++] = a;
    }
  d.used = w;
  reindex(d);
}
Result Sequencer::clear(Target a) {
  if (!valid(a)) return bad();
  if (d.rec == a.track && d.recordSlot == a.slot) return {Status::Busy};
  if (d.track[a.track].slot == a.slot) releaseRaw(a.track);
  prune(a);
  d.patterns[a.track][a.slot].curve.enabled = false;
  return {};
}
Result Sequencer::copy(Target from, Target to) {
  if (!valid(from) || !valid(to) || same(from, to)) return bad();
  int n = 0;
  for (int i = 0; i < d.passCount; i++)
    n += same(from, d.passes[i].target) - same(to, d.passes[i].target);
  if (d.used + countRows(d, from) - countRows(d, to) > maxRows || d.passCount + n > maxPasses)
    return full();
  auto r = clear(to);
  if (!r) return r;
  r = pattern(to, pattern(from));
  if (!r) return r;
  uint16_t map[maxPasses + 1]{};
  Id last = 0, group = 0;
  int np = d.passCount;
  for (int i = 0; i < np; i++)
    if (same(from, d.passes[i].target)) {
      auto p = d.passes[i];
      if (p.group != last) {
        last = p.group;
        group = id();
      }
      startPass(to, group);
      d.passes[d.passCount - 1].muted = p.muted;
      map[i + 1] = d.passCount;
    }
  int nr = d.used;
  for (int i = 0; i < nr; i++)
    if (at(d.items[i], from)) {
      auto a = d.items[i];
      a.track = to.track;
      a.slot = to.slot;
      a.id = id();
      a.firstLap = 0;
      a.passIndex = map[a.passIndex];
      d.items[d.used++] = a;
      linkRow(d, d.used - 1);
    }
  d.stats.peakRows = std::max(d.stats.peakRows, uint32_t(d.used));
  return {};
}
Id Sequencer::startPass(Target t, Id group) {
  if (d.passCount == maxPasses) return 0;
  auto &p = d.passes[d.passCount++];
  p = {id(), group, t, false};
  return p.id;
}
Result Sequencer::mutePass(Id key, bool mute) {
  for (int i = 0; i < d.passCount; i++)
    if (d.passes[i].id == key) {
      auto &p = d.passes[i];
      if (p.muted != mute) {
        if (mute && d.track[p.target.track].slot == p.target.slot) releaseRaw(p.target.track, p.id);
        p.muted = mute;
        d.track[p.target.track].dirty = true;
      }
      return {Status::Applied, key};
    }
  return bad();
}
Result Sequencer::undo(Target t) {
  if (!valid(t)) return bad();
  if (d.rec == t.track && d.recordSlot == t.slot) return {Status::Busy};
  Id group = 0;
  for (int i = 0; i < d.passCount; i++)
    if (same(t, d.passes[i].target)) group = d.passes[i].group;
  if (!group) return {Status::Empty};
  if (d.track[t.track].slot == t.slot) releaseRaw(t.track, 0, group);
  uint16_t map[maxPasses + 1]{};
  int n = 0;
  for (int i = 0; i < d.passCount; i++)
    if (d.passes[i].group != group) {
      d.passes[n++] = d.passes[i];
      map[i + 1] = n;
    }
  d.passCount = n;
  int w = 0;
  for (int i = 0; i < d.used; i++) {
    auto a = d.items[i];
    if (a.passIndex && !map[a.passIndex]) continue;
    a.passIndex = map[a.passIndex];
    d.items[w++] = a;
  }
  d.used = w;
  reindex(d);
  return {Status::Applied, group};
}
} // namespace mini
