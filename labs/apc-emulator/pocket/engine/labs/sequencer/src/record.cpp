#include "internal.hpp"
namespace mini {
using namespace detail;
Result Sequencer::overdub(int tr) {
  if (!valid(tr)) return bad();
  if (!d.running || !d.track[tr].enabled || d.rec >= 0) return {Status::Busy};
  if (d.used == maxRows || d.passCount == maxPasses) return full();
  d.rec = tr;
  d.recordSlot = d.track[tr].slot;
  d.group = id();
  d.pass = 0;
  d.recLap = d.track[tr].lap;
  return {Status::Applied, d.group};
}
void Sequencer::endTake() {
  if (d.freeTake) {
    closeFree();
    return;
  }
  d.rec = -1;
  d.group = d.pass = 0;
}
Result Sequencer::beginFree(Target a) {
  if (!valid(a)) return bad();
  if (d.rec >= 0 || countRows(d, a) || pattern(a).curve.enabled) return {Status::Busy};
  if (d.used == maxRows || d.passCount == maxPasses) return full();
  d.freeTake = true;
  d.start = d.now;
  d.rec = a.track;
  d.recordSlot = a.slot;
  d.group = id();
  d.pass = 0;
  return {Status::Applied, d.group};
}
Result Sequencer::closeFree() {
  if (!d.freeTake) return {Status::Empty};
  auto length = d.now - d.start;
  Target a{d.rec, d.recordSlot};
  Id g = d.group;
  d.freeTake = false;
  bool empty = !d.pass;
  endTake();
  if (!length || empty) {
    prune(a);
    return {Status::Empty};
  }
  length = std::clamp<Frame>(length, 500, maxLength / 100);
  Pattern p;
  p.freeFrames = length;
  p.length = Tick(length) * 100;
  d.patterns[a.track][a.slot] = p;
  launch(a.track, a.slot);
  play();
  return {Status::Applied, g};
}
Result Sequencer::beats(Target x, int count, bool setTempo) {
  if (!valid(x) || count < 1 || count > 256) return bad();
  auto &p = d.patterns[x.track][x.slot];
  if (!p.freeFrames) return bad();
  Tick length = beat * count;
  Time bpm = (length * unit + p.freeFrames / 2) / p.freeFrames;
  if (bpm < 20000 || bpm > 300000) return bad();
  // Reinterpret the original time span as a beat count. Phase and wall-time period stay put.
  auto scale = [&](Tick t) { return (t * length + p.length / 2) / p.length; };
  for (int i = 0; i < d.used; i++)
    if (at(d.items[i], x)) {
      auto &a = d.items[i];
      a.at = std::min(length - 1, scale(a.at));
      if (a.gate) a.gate = std::clamp<Tick>(scale(a.gate), 1, maxLength);
    }
  auto &t = d.track[x.track];
  if (t.slot == x.slot) {
    // Carry phase at full resolution, including the fractional unit left by
    // earlier beat changes. Split before multiplying to stay within uint64_t.
    auto den = motion(d, x.track).denominator;
    uint64_t oldPhase = uint64_t(t.pos) * den + t.remainder;
    uint64_t phase = oldPhase / p.length * length + (oldPhase % p.length) * length / p.length;
    t.pos = phase / den;
    t.remainder = setTempo ? 0 : phase % den;
    t.prev = t.pos - 1;
    t.dirty = true;
  }
  p.length = length;
  if (setTempo) {
    tempo(int(bpm));
    p.freeFrames = 0;
    // The first loop supplies both pulse and phase when it sets the clock.
    if (t.slot == x.slot && d.running) {
      d.position = Time(t.lap) * period(p) + t.pos;
      d.cueFrom = d.position;
      d.historyStart = d.historyCount = 0;
      d.droppedBefore = -1;
      d.skipped = 0;
    }
  }
  return {};
}
Result Sequencer::record(Midi m) {
  if (d.running) {
    if (d.historyCount == historySize) {
      d.droppedBefore = d.history[d.historyStart].position;
      d.historyStart = (d.historyStart + 1) % historySize;
      --d.historyCount;
      ++d.stats.historyWraps;
    }
    d.history[(d.historyStart + d.historyCount++) % historySize] = {d.position - d.skipped, m};
  }
  if (d.rec < 0 || (!d.running && !d.freeTake)) return {};
  auto &t = d.track[d.rec];
  Target x{d.rec, d.recordSlot};
  if (d.used >= maxRows) {
    ++d.stats.overflow;
    return full();
  }
  if (d.freeTake && d.now - d.start >= Frame(maxLength / 100)) {
    ++d.stats.overflow;
    return full();
  }
  Time pos = d.freeTake ? Time(d.now - d.start) * 100 * unit : t.pos;
  uint32_t lap = d.freeTake ? 0 : t.lap;
  if (!d.freeTake && pos >= period(pattern(x))) {
    pos %= period(pattern(x));
    ++lap;
  }
  if (!d.pass || lap != d.recLap) {
    auto p = startPass(x, d.group);
    if (!p) {
      ++d.stats.overflow;
      return full();
    }
    d.pass = p;
    d.recLap = lap;
  }
  // Monitoring is a separate cable. Never emit a freshly received message on this trip.
  return insert(x, {pos / unit, 0, m}, d.pass, d.freeTake ? 0 : lap + 1);
}
Result Sequencer::capture(Target x, bool launchNew) {
  if (!valid(x)) return bad();
  if (d.rec >= 0) return {Status::Busy};
  // The downbeat belongs to the score. History covers only time actually played.
  const auto end = (d.position / measure) * measure - d.skipped;
  if (end < 2 * measure) return {Status::TooShort};
  const auto begin = end - 2 * measure;
  if (d.droppedBefore >= begin) return {Status::HistoryLost};
  auto &t = d.track[x.track];
  bool layer = t.enabled && t.slot == x.slot && (countRows(d, x) || pattern(x).curve.enabled);
  if (!layer && (countRows(d, x) || pattern(x).curve.enabled)) return {Status::Busy};
  auto len = layer ? pattern(x).length : 2 * bar;
  // Anchor captured events at their original phase in A, even when A is not bar aligned.
  Time origin = 0;
  auto relative = [&](Time dt) {
    if (!layer) return dt;
    if (t.mix.speed > 0) return dt * 2;
    if (t.mix.speed < 0) return dt / 2;
    return dt;
  };
  if (layer) origin = mod(t.pos - relative(d.position - d.skipped - begin), len * unit);
  int needed = 0, passes = 0;
  Time lap = -1;
  auto visit = [&](auto add) {
    for (int i = 0; i < d.historyCount; i++) {
      const auto &h = d.history[(d.historyStart + i) % historySize];
      if (h.position < begin || h.position >= end) continue;
      Time when = (origin + relative(h.position - begin)) / unit;
      add(h.midi, when);
    }
  };
  visit([&](Midi, Time when) {
    ++needed;
    if (lap != when / len) {
      lap = when / len;
      passes++;
    }
  });
  if (!needed) return {Status::Empty};
  if (d.used + needed > maxRows || d.passCount + passes > maxPasses ||
      (!layer && launchNew && d.running && d.pendingCount >= maxRequests))
    return full();
  if (!layer) {
    if (t.slot == x.slot) t.enabled = false;
    Pattern p;
    p.length = len;
    d.patterns[x.track][x.slot] = p;
  }
  Id group = id(), pass = 0;
  lap = -1;
  visit([&](Midi m, Time when) {
    if (lap != when / len) {
      lap = when / len;
      pass = startPass(x, group);
    }
    insert(x, {when % len, 0, m}, pass);
  });
  if (!layer && launchNew) {
    if (d.running) return request({Op::Launch, x, When::NextBar, 0, {}, group});
    launch(x.track, x.slot);
  }
  return {Status::Applied, group};
}
} // namespace mini
