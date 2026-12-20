#include "internal.hpp"
#include "mini/cues.hpp"
namespace mini {
using namespace detail;

// Ordered queue for obligations only. Pattern attacks always come from the live rows.
// Edits, a new launcher and Stop can therefore replace any step before handoff.
void Sequencer::push(Tail a) {
  if (d.queueCount >= queueSize) {
    d.stats.overflow++;
    return;
  }
  int index = d.queueCount++;
  while (index > 0 && d.queue[index - 1].due > a.due) {
    d.queue[index] = d.queue[index - 1];
    --index;
  }
  d.queue[index] = a;
  d.stats.peakQueue = std::max(d.stats.peakQueue, uint32_t(d.queueCount));
}
void Sequencer::send(int tr, Midi v, Port port, Id key, bool literal) {
  if (port != Port::Cue) {
    if (v.on()) {
      if (d.voiceCount < maxVoices) {
        d.voices[d.voiceCount++] = {{v, tr, port, key}, literal};
        d.stats.peakVoices = std::max(d.stats.peakVoices, uint32_t(d.voiceCount));
      } else
        ++d.stats.overflow;
    }
    if (v.off()) {
      for (int i = 0; i < d.voiceCount; i++) {
        const auto &a = d.voices[i];
        auto &u = a.voice;
        if (tr != u.track || port != u.port || !sameNote(u.midi, v) || (!literal && key && u.id != key))
          continue;
        --d.voiceCount;
        for (int j = i; j < d.voiceCount; j++)
          d.voices[j] = d.voices[j + 1];
        break;
      }
    }
  }
  d.stats.emitted++;
  if (out_.send) out_.send(out_.context, {d.now, d.position / unit, v, port, uint8_t(tr), key});
}
void Sequencer::hit(int tr, Midi v, Port port, Time length, Id key, bool echo) {
  auto &mix = d.track[tr].mix;
  // Reserve the release before emitting a generated attack. Echoes admit complete pairs.
  if (d.queueCount == queueSize) {
    ++d.stats.overflow;
    return;
  }
  Midi off = v;
  off.status = 128 | (v.status & 15);
  off.b = 0;
  push({d.clock + length, off, key, uint8_t(tr), port});
  send(tr, v, port, key);
  if (!echo) return;
  for (int k = 1; k <= mix.echoes; k++) {
    if (d.queueCount + 2 > queueSize) {
      ++d.stats.overflow;
      break;
    }
    auto when = d.clock + k * mix.delay * unit;
    v.b = std::max(1, v.b * 2 / 3);
    push({when, v, key, uint8_t(tr), Port::Echo});
    push({when + length, off, key, uint8_t(tr), Port::Echo});
  }
}
// Only authored gates get grid swing. Literal MIDI already contains the player's
// feel. Preserve late offsets and both sides of releases near the wrap.
static Tick startTick(const Track &t, const Pattern &p, const Item &a) {
  Tick tick = a.at;
  if (isReversed(t)) {
    const auto cell = std::min(step, p.length);
    tick = mod(p.length - cell - (tick / cell) * cell + tick % cell, p.length);
  }
  if (a.gate && t.mix.swing && ((tick / step) & 1))
    tick += t.mix.swing * (std::min(step - tick % step, p.length - tick)) / 100;
  return tick;
}
void Sequencer::releaseRaw(int tr, Id pass, Id group) {
  // A literal recording has no automatic gate. On interruption, carry only releases
  // actually present in this pattern. No repair is attempted for a missing key-up.
  const auto &t = d.track[tr];
  Target x{tr, t.slot};
  auto len = period(pattern(x));
  for (int i = 0; i < d.voiceCount; i++) {
    auto &a = d.voices[i];
    const auto &v = a.voice;
    if (v.track != tr || v.port != Port::Playback || !a.carryRelease) continue;
    Time soon = len;
    Midi release{};
    int passIndex = 0;
    for (int link = d.first[tr][t.slot]; link; link = d.next[link - 1]) {
      auto &row = d.items[link - 1];
      if (row.at * unit >= len || !row.midi.off() || muted(d, row)) continue;
      auto m = transform(t.mix, row.midi);
      if (!sameNote(v.midi, m)) continue;
      auto atTime = startTick(t, d.patterns[tr][t.slot], row) * unit;
      auto delta = atTime > t.prev && atTime <= t.pos ? Time(0) : mod(atTime - t.pos, len);
      if (delta < soon) {
        soon = delta;
        release = m;
        passIndex = row.passIndex;
      }
    }
    // A pass mute or undo only transfers a release that will disappear.
    if (pass && (!passIndex || d.passes[passIndex - 1].id != pass)) continue;
    if (group && (!passIndex || d.passes[passIndex - 1].group != group)) continue;
    if (release.status) {
      a.carryRelease = false;
      auto speed = motion(d, tr).rounded();
      if (d.queueCount < queueSize)
        push({d.clock + soon / speed * d.rate + (soon % speed) * d.rate / speed, release, v.id,
              uint8_t(tr), v.port});
      else {
        ++d.stats.overflow;
        send(tr, release, v.port, v.id);
        --i;
      }
    }
  }
}

Result Sequencer::arp(const Arp &a) {
  if (a.interval < beat / 64 || a.interval > bar * 4 || a.gate < 1 || a.gate > 400 || a.octaves < 1 ||
      a.octaves > 4 || a.order > Order::Random)
    return bad();
  if (!a.latch && d.arp.latch && d.pressed == 0) d.keyCount = 0;
  d.arp = a;
  return {};
}
void Sequencer::held(Midi v, int tr) {
  if (v.on()) {
    if (!d.pressed && d.arp.latch) d.keyCount = 0;
    if (d.down[v.a]) return;
    if (d.keyCount == 16) {
      ++d.stats.overflow;
      return;
    }
    d.down[v.a] = true;
    ++d.pressed;
    if (!d.keyCount) {
      d.arpStep = 0;
      d.arpTrack = tr;
      d.arpDue = d.clock + (d.running ? mod(-d.position, d.arp.interval * unit) : 0);
    }
    for (int i = 0; i < d.keyCount; i++)
      if (d.keys[i].a == v.a) return;
    d.keys[d.keyCount++] = v;
  } else if (v.off() && d.down[v.a]) {
    d.down[v.a] = false;
    --d.pressed;
    if (d.arp.latch) return;
    for (int i = 0; i < d.keyCount; i++)
      if (d.keys[i].a == v.a) {
        d.keyCount--;
        for (int j = i; j < d.keyCount; j++)
          d.keys[j] = d.keys[j + 1];
        break;
      }
  }
}
void Sequencer::runArp() {
  auto &a = d.arp;
  auto t = d.arpTrack;
  Midi keys[16];
  for (int i = 0; i < d.keyCount; i++) {
    int k = i;
    if (a.order != Order::Played)
      while (k && keys[k - 1].a > d.keys[i].a) {
        keys[k] = keys[k - 1];
        --k;
      }
    keys[k] = d.keys[i];
  }
  int n = d.keyCount * a.octaves;
  int index = d.arpStep % n;
  if (a.order == Order::Down) index = n - 1 - index;
  if (a.order == Order::Bounce && n > 1) {
    index = d.arpStep % (n * 2 - 2);
    if (index >= n) index = 2 * n - 2 - index;
  }
  if (a.order == Order::Random) index = hash(d.arpStep + d.seed) % n;
  Midi m = keys[index % d.keyCount];
  m.a = std::min(127, m.a + 12 * (index / d.keyCount));
  if (audible(d, t))
    hit(t, transform(d.track[t].mix, m), Port::Arp, a.interval * unit * a.gate / 100, 0, true);
  ++d.arpStep;
  d.arpDue += a.interval * unit;
}

// A plain, chronological slot can walk its existing links. Other slots
// need the full search to respect swing, repeats, direction and automation.
static bool inTimeOrder(const State &d, int tr) {
  const auto &t = d.track[tr];
  if (t.mix.swing || isReversed(t) || d.patterns[tr][t.slot].curve.enabled) return false;
  uint32_t last = 0;
  for (int link = d.first[tr][t.slot]; link; link = d.next[link - 1]) {
    const auto &a = d.items[link - 1];
    if (a.at < last || a.repeats != 1) return false;
    last = a.at;
  }
  return true;
}
// Play and preview share the event traversal and deterministic probability draw.
// A compact cache records only the next trigger. Row order breaks simultaneous ties.
template <class Visit> static void triggers(const State &d, int tr, Visit visit) {
  const auto &t = d.track[tr];
  const auto &p = d.patterns[tr][t.slot];
  // An edit, launch, seek or wrap invalidates both the proof of ordering
  // and the cursor. A preview of a dirty slot always takes the full path.
  const bool ordered = !t.dirty && t.ordered;
  int link = ordered && t.next.row >= 0 ? t.next.row + 1 : d.first[tr][t.slot];
  for (; link; link = d.next[link - 1]) {
    const int i = link - 1;
    const auto &a = d.items[i];
    if (a.at >= p.length || a.firstLap > t.lap || muted(d, a)) continue;
    if (a.every > 1 && (t.lap + 1) % a.every != 0) continue;
    if (a.chance != 100 && hash(d.seed ^ a.id ^ (t.lap * 0x9e3779b9U)) % 100 >= a.chance) continue;
    Tick tick = startTick(t, p, a);
    for (int j = 0; j < a.repeats; ++j) {
      Time when = (tick + (j ? j * Tick(a.gate) / a.repeats : 0)) * unit;
      if (when >= period(p)) break;
      if (when > t.prev && !visit(Next{when, i, j})) {
        if (ordered) return;
        break;
      }
    }
  }
  if (p.curve.enabled) {
    int points = p.curve.linear ? 64 : 16;
    int k = t.prev < 0 ? 0 : int((t.prev + 1) * points / period(p));
    while (k < points && k * period(p) / points <= t.prev)
      ++k;
    if (k < points) visit(Next{k * period(p) / points, -2, k});
  }
}
void Sequencer::findNext(int tr, Next &n) const {
  Next best{period(d.patterns[tr][d.track[tr].slot]), -1, 0};
  triggers(d, tr, [&](Next candidate) {
    if (candidate.time < best.time) best = candidate;
    return false;
  });
  n = best; // n can alias the current cursor.
}
static Midi automation(const Pattern &p, int k) {
  auto &c = p.curve;
  int i = c.linear ? k / 4 : k;
  int value = c.values[i];
  if (c.linear) value += (int(c.values[(i + 1) % 16]) - value) * (k % 4) / 4;
  return Midi::cc(c.cc, value, c.channel);
}
bool Sequencer::preview(int tr, Preview &out) const {
  if (!valid(tr)) return false;
  const auto &t = d.track[tr];
  if (!t.enabled) return false;
  Next n = t.next;
  if (t.dirty) findNext(tr, n);
  if (n.row == -1) return false;
  if (n.row == -2)
    out = {(n.time - t.pos) / unit, automation(d.patterns[tr][t.slot], n.repeat), 0};
  else {
    const auto &item = d.items[n.row];
    out = {(n.time - t.pos) / unit, transform(t.mix, item.midi), item.id};
  }
  return true;
}
void Sequencer::renderTrack(int tr) {
  auto &t = d.track[tr];
  auto &p = d.patterns[tr][t.slot];
  if (t.dirty) {
    t.ordered = inTimeOrder(d, tr);
    t.next.row = -1;
    t.dirty = false;
    findNext(tr, t.next);
  }
  if (t.next.time > t.pos) return;
  if (audible(d, tr)) {
    triggers(d, tr, [&](Next event) {
      if (event.time > t.pos) return false;
      if (event.row == -2) {
        send(tr, automation(p, event.repeat), Port::Control, 0);
        return false;
      }
      const auto &a = d.items[event.row];
      Midi m = transform(t.mix, a.midi);
      if (!a.gate)
        send(tr, m, Port::Playback, a.id, true);
      else {
        Time gate = Time(a.gate) * unit;
        if (a.repeats > 1) gate = gate / a.repeats * 3 / 4;
        Time speed = motion(d, tr).rounded();
        Time remaining = std::max<Time>(1, gate - (t.pos - event.time));
        Time dur = speed == d.rate
                       ? remaining
                       : (remaining / speed) * d.rate + (remaining % speed) * d.rate / speed;
        hit(tr, m, Port::Playback, std::max<Time>(1, dur), a.id, true);
      }
      return true;
    });
  }
  t.prev = t.pos;
  findNext(tr, t.next);
}
void Sequencer::applyDue() {
  // Consume commands before handing off any new attacks at this frame.
  for (int i = 0; i < d.pendingCount;) {
    const auto a = d.pending[i];
    bool due = a.request.when == When::AtFrame ? a.request.frame <= d.now
                                               : d.running && a.at * unit <= d.position;
    if (!due) {
      ++i;
      continue;
    }
    --d.pendingCount;
    for (int j = i; j < d.pendingCount; j++)
      d.pending[j] = d.pending[j + 1];
    report(execute(a.request).status, a.request.id);
    if (a.request.op == Op::One) i = 0;
  }
}
void Sequencer::cycle() {
  if (d.sync == Clock::Following) {
    if (d.now - d.lastPulse >= 7200) {
      d.sync = Clock::Freewheel;
      d.nPulses = 0;
    } else if (d.now >= d.smoothing) {
      int diff = d.target - d.rate;
      d.rate += std::clamp(diff, -500, 500);
      d.smoothing = d.now + 240;
    }
  }
  if (d.pendingCount) applyDue();
  // A known Stop wins. Direct score actions precede this frame's other
  // sequencer outputs, so even an owed echo follows the current wiring.
  if (d.running && d.cues) {
    const Tick first = (d.cueFrom + unit - 1) / unit;
    d.nextCue = d.cues->visit(first, d.position / unit, d.now, [&](const CueOutput &cue) {
      // A score tempo must not drop an acquired external clock or its freewheel.
      if (cue.kind == CueKind::Tempo && d.sync == Clock::Internal)
        d.target = d.rate = cue.value;
      ++d.stats.cues;
      if (out_.cue) out_.cue(out_.context, cue);
    });
  }
  if (d.running && out_.pulse && d.position - d.position % (quarter / 24) >= d.cueFrom)
    out_.pulse(out_.context, d.now);
  int consumed = 0;
  while (consumed < d.queueCount && d.queue[consumed].due <= d.clock) {
    auto &a = d.queue[consumed++];
    send(a.track, a.midi, a.port, a.id);
  }
  if (consumed) {
    d.queueCount -= consumed;
    for (int i = 0; i < d.queueCount; i++)
      d.queue[i] = d.queue[i + consumed];
  }
  if (d.keyCount && d.arpDue <= d.clock) runArp();
  if (!d.running) return;
  for (int j = 0; j < tracks; j++) {
    auto &t = d.track[j];
    if (!t.enabled) continue;
    auto &p = d.patterns[j][t.slot];
    if (t.pos >= period(p)) {
      if (t.next.time < period(p) || t.dirty) renderTrack(j);
      auto residual = t.pos - period(p);
      if (t.count) {
        t.index = (t.index + 1) % t.count;
        launch(j, t.chain[t.index], true);
      } else if (!p.loop) {
        stopTrack(j);
        continue;
      } else
        ++t.lap;
      t.pos = residual;
      t.prev = -1;
      t.dirty = true;
    }
    renderTrack(j);
  }
}
Frame Sequencer::nextWake(Frame end) {
  Frame span = end - d.now;
  auto after = [&](Time dt, Time slope) {
    if (dt <= 0)
      span = 1;
    else if (Frame((dt - 1) / slope + 1) < span)
      span = Frame((dt - 1) / slope + 1);
  };
  if (d.running)
    for (int j = 0; j < tracks; j++) {
      const auto &t = d.track[j];
      if (!t.enabled) continue;
      const auto m = motion(d, j);
      const auto dt = t.next.time - t.pos;
      if (dt <= 0)
        span = 1;
      else {
        // The largest permitted free loop at half speed fits in unsigned 64 bits.
        auto distance = uint64_t(dt) * m.denominator - t.remainder;
        if (distance <= m.numerator)
          span = 1;
        else if (span <= 1000000 && distance > span * m.numerator)
          continue;
        else if ((distance - 1) / m.numerator < span)
          span = 1 + (distance - 1) / m.numerator;
      }
    }
  if (d.running && out_.pulse) after(quarter / 24 - d.position % (quarter / 24), d.rate);
  if (d.running && d.cues && d.nextCue >= 0) after(d.nextCue * unit - d.position, d.rate);
  if (d.queueCount) after(d.queue[0].due - d.clock, d.rate);
  if (d.keyCount) after(d.arpDue - d.clock, d.rate);
  for (int i = 0; i < d.pendingCount; i++) {
    const auto &p = d.pending[i];
    if (p.request.when == When::AtFrame)
      span = std::min(span, p.request.frame - d.now);
    else if (d.running)
      after(p.at * unit - d.position, d.rate);
  }
  if (d.sync == Clock::Following)
    span = std::min(span, std::min(d.smoothing, d.lastPulse + 7200) - d.now);
  return std::max<Frame>(1, span);
}
void Sequencer::advanceClocks(Frame frames) {
  // Rate is constant within this span. Include silent bars, even when a caller
  // services several in one go. Nothing on the endpoint has been delivered.
  if (d.running && out_.boundary) {
    const Time from = d.position - d.skipped;
    const Time through = from + Time(frames) * d.rate;
    for (Time n = from / measure + 1; n <= through / measure; ++n) {
      const auto offset = (n * measure - from + d.rate - 1) / d.rate;
      const Tick score = (d.position + offset * d.rate) / unit;
      out_.boundary(out_.context, {d.now + Frame(offset), score, uint64_t(n), d.rate});
    }
  }
  d.now += frames;
  d.clock += Time(frames) * d.rate;
  if (!d.running) return;
  d.position += Time(frames) * d.rate;
  // The endpoint is unserved. A new edit cannot fill in earlier frames of the span.
  d.cueFrom = d.position - d.rate + 1;
  for (int j = 0; j < tracks; j++) {
    auto &t = d.track[j];
    if (!t.enabled) continue;
    const auto m = motion(d, j);
    auto delta = frames * m.numerator + t.remainder;
    if (m.denominator == 1) {
      t.pos += Time(delta);
      t.prev = t.pos - Time(m.numerator);
    } else {
      t.pos += Time(delta / m.denominator);
      t.remainder = delta % m.denominator;
      t.prev = t.pos - Time((m.numerator + m.denominator - 1 - t.remainder) / m.denominator);
    }
  }
}
void Sequencer::advance(Frame frames) {
  service(d.now + frames, -1);
}
void Sequencer::service(Frame end, Time stopAt) {
  while (d.now < end) {
    auto before = d.stats.emitted;
    cycle();
    d.stats.peakBurst = std::max(d.stats.peakBurst, d.stats.emitted - before);
    Frame limit = end;
    if (stopAt >= 0) {
      if (!d.running) break;
      if (d.position >= stopAt) {
        // A scheduled markOne may have crossed the step during this cycle.
        d.cueFrom = d.position + 1;
        break;
      }
      limit = d.now + (stopAt - d.position + d.rate - 1) / d.rate;
    }
    advanceClocks(nextWake(limit));
    if (stopAt >= 0 && d.position >= stopAt) break;
  }
}
} // namespace mini
