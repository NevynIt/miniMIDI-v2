#include "internal.hpp"
namespace mini {
using namespace detail;
Result Sequencer::tempo(int bpm) {
  if (bpm < 20000 || bpm > 300000) return bad();
  d.target = d.rate = bpm;
  d.sync = Clock::Internal;
  d.nPulses = 0;
  return {};
}
void Sequencer::pulse() {
  // A short moving window rejects duplicates and smooths packet jitter.
  if (d.nPulses && d.now - d.lastPulse < 380) return;
  if (d.now - d.lastPulse > 6000) d.nPulses = 0;
  d.lastPulse = d.now;
  unsigned k = d.nPulses % 6;
  if (d.nPulses >= 6) {
    auto interval = d.now - d.pulses[k];
    d.target = std::clamp(int((720000000 + interval / 2) / interval), 20000, 300000);
    if (d.sync != Clock::Following) d.smoothing = d.now;
    d.sync = Clock::Following;
  }
  d.pulses[k] = d.now;
  ++d.nPulses;
}
void Sequencer::play() {
  if (d.running) return;
  if (!d.paused) ++d.run;
  d.running = true;
  d.paused = false;
  if (d.keyCount) d.arpDue = d.clock + mod(-d.position, d.arp.interval * unit);
}
void Sequencer::pause() {
  if (d.running) {
    d.running = false;
    d.paused = true;
  }
}
void Sequencer::advanceStep() {
  const Time grid = step * unit;
  const Time target = (d.position / grid + 1) * grid;
  play();
  while (d.running && d.position < target) {
    // At an external tempo ramp the next increment can change on each service.
    advance(d.sync == Clock::Following ? 1 : (target - d.position + d.rate - 1) / d.rate);
  }
  pause();
}
void Sequencer::stop() {
  stopTransport(true);
}
void Sequencer::stopTransport(bool rewind) {
  if (d.freeTake)
    closeFree();
  else
    endTake();
  for (int tr = 0; tr < tracks; tr++) {
    auto &t = d.track[tr];
    releaseRaw(tr);
    if (!rewind) continue;
    if (t.count) t.slot = t.chain[0];
    t.index = 0;
    t.pos = 0;
    t.prev = -1;
    t.remainder = 0;
    t.dirty = true;
    t.lap = 0;
  }
  for (int i = 0; i < d.used; i++)
    d.items[i].firstLap = 0;
  while (d.pendingCount)
    cancelSlot(d.pendingCount - 1);
  d.running = d.paused = false;
  if (rewind) d.position = 0;
  d.historyCount = d.historyStart = 0;
  d.droppedBefore = -1;
  d.skipped = 0;
  d.keyCount = d.arpStep = d.pressed = 0;
  for (auto &x : d.down)
    x = false;
}
void Sequencer::panic() {
  stop();
  d.queueCount = 0;
  // Explicit emergency command. Normal Stop preserves committed tails.
  while (d.voiceCount) {
    auto v = d.voices[0].voice;
    v.midi.status = 128 | (v.midi.status & 15);
    v.midi.b = 0;
    send(v.track, v.midi, v.port, v.id);
  }
  for (int ch = 0; ch < 16; ch++) {
    send(ch % tracks, Midi::cc(64, 0, ch), Port::Direct, 0);
    send(ch % tracks, Midi::cc(123, 0, ch), Port::Direct, 0);
  }
}
Result Sequencer::seek(Tick pos) {
  if (pos < 0 || pos > beat * 1000000 || d.freeTake) return bad();
  // Pending musical requests are one-shots. Drop only the skipped ones. The
  // landing itself is still open, and absolute deadlines use a different clock.
  for (int i = d.pendingCount - 1; i >= 0; --i) {
    const auto &p = d.pending[i];
    if (p.request.when != When::AtFrame && p.at < pos) cancelSlot(i);
  }
  const Time delta = pos * unit - d.position;
  d.skipped += delta;
  d.position += delta;
  auto follows = [&](int tr) { return !d.patterns[tr][d.track[tr].slot].freeFrames; };
  // A later Stop or launch must not go looking for an old key-up in the
  // destination pattern. A real release that we play there still works.
  for (int i = 0; i < d.voiceCount; ++i) {
    auto &v = d.voices[i];
    if (delta && v.voice.port == Port::Playback && follows(v.voice.track)) v.carryRelease = false;
  }
  for (int i = 0; i < d.used; i++)
    if (d.items[i].firstLap && follows(d.items[i].track)) d.items[i].firstLap = 0;
  for (int j = 0; j < tracks; j++) {
    auto &t = d.track[j];
    if (!follows(j)) continue;
    Time phase = d.position;
    if (t.mix.speed > 0) phase *= 2;
    if (t.mix.speed < 0) phase /= 2;
    if (t.count) {
      Time total = 0;
      for (int k = 0; k < t.count; k++)
        total += period(d.patterns[j][t.chain[k]]);
      phase %= total;
      t.index = 0;
      while (t.index + 1 < t.count && phase >= period(d.patterns[j][t.chain[t.index]])) {
        phase -= period(d.patterns[j][t.chain[t.index]]);
        t.index++;
      }
      t.slot = t.chain[t.index];
    }
    const auto &pattern = d.patterns[j][t.slot];
    const auto len = period(pattern);
    if (!t.count && !pattern.loop && phase >= len) t.enabled = false;
    if (d.rec == j && (!t.enabled || t.slot != d.recordSlot)) endTake();
    t.lap = phase / len;
    t.pos = phase % len;
    t.prev = t.pos - 1;
    t.remainder = 0;
    t.dirty = true;
  }
  if (d.running && d.keyCount) d.arpDue = d.clock + mod(-d.position, d.arp.interval * unit);
  return {};
}
void Sequencer::markOne() {
  if (!d.running) return;
  auto phase = d.position % measure;
  if (phase) {
    d.position += measure - phase;
  }
  if (d.keyCount) d.arpDue = d.clock;
}
void Sequencer::stopTrack(int j) {
  if (d.rec == j && !d.freeTake) endTake();
  releaseRaw(j);
  d.track[j].enabled = false;
}
void Sequencer::launch(int tr, int slot, bool inChain) {
  auto &t = d.track[tr];
  if (d.rec == tr && !d.freeTake) endTake();
  releaseRaw(tr);
  for (int i = 0; i < d.used; i++)
    if (d.items[i].track == tr) d.items[i].firstLap = 0;
  t.slot = slot;
  t.pos = 0;
  t.prev = -1;
  t.remainder = 0;
  t.lap = 0;
  t.dirty = true;
  t.enabled = true;
  if (!inChain) t.index = t.count = 0;
}
static bool selection(Op op) {
  return op == Op::Launch || op == Op::StopTrack || op == Op::Sync;
}
void Sequencer::cancelSlot(int i) {
  Id token = d.pending[i].request.id;
  d.pendingCount--;
  for (int k = i; k < d.pendingCount; k++)
    d.pending[k] = d.pending[k + 1];
  report(Status::Cancelled, token);
}
Result Sequencer::cancel(Id key) {
  bool found = false;
  for (int i = d.pendingCount - 1; i >= 0; i--)
    if (d.pending[i].request.id == key) {
      cancelSlot(i);
      found = true;
    }
  return found ? Result{Status::Cancelled, key} : bad();
}
Result Sequencer::execute(const Request &r) {
  int tr = r.target.track;
  switch (r.op) {
  case Op::Launch:
    launch(tr, r.target.slot);
    break;
  case Op::StopTrack:
    stopTrack(tr);
    break;
  case Op::Stop:
    stop();
    break;
  case Op::Play:
    play();
    break;
  case Op::One:
    markOne();
    break;
  case Op::Overdub:
    return overdub(tr);
  case Op::EndTake:
    if (d.freeTake) return closeFree();
    endTake();
    break;
  case Op::Sync:
    launch(tr, r.target.slot);
    d.patterns[tr][r.target.slot].freeFrames = 0;
    break;
  case Op::Send:
    send(tr, r.data, Port::Direct, r.id, true);
    break;
  case Op::Cue:
    send(tr, r.data, Port::Cue, r.id);
    break;
  default:
    return bad();
  }
  return {};
}
Result Sequencer::request(Request r) {
  if (!r.id) r.id = id();
  if (!valid(r.target) || r.op > Op::One || r.when > When::AtPosition ||
      (r.when == When::AtPosition && (r.position < 0 || r.position > beat * 1000000)) ||
      ((r.op == Op::Send || r.op == Op::Cue) && !valid(r.data)))
    return report(Status::Invalid, r.id);
  if (r.op == Op::Scene) {
    const auto &s = d.scenes[r.target.slot];
    int n = 0;
    for (int part : s.slots)
      n += part != keep;
    if (r.when != When::Now && n + d.pendingCount > maxRequests) return report(Status::Full, r.id);
    Result answer{Status::Applied, r.id};
    for (int i = 0; i < tracks; i++) {
      if (s.slots[i] == keep) continue;
      Request child = r;
      child.op = s.slots[i] == halt ? Op::StopTrack : Op::Launch;
      child.target = {i, std::max(0, s.slots[i])};
      answer = request(child);
    }
    return answer;
  }
  if (r.when == When::Now || (r.when == When::AtFrame && r.frame <= d.now) ||
      (r.when == When::AtPosition && r.position * unit <= d.position)) {
    if (r.when == When::AtFrame && r.frame < d.now) {
      d.stats.late++;
      d.stats.maxLate = std::max(d.stats.maxLate, d.now - r.frame);
    }
    return report(execute(r).status, r.id);
  }
  const Tick due = r.when == When::AtPosition ? r.position : (d.position / measure + 1) * bar;
  if (selection(r.op))
    for (int i = d.pendingCount - 1; i >= 0; i--) {
      const auto &a = d.pending[i];
      const auto &p = a.request;
      if (selection(p.op) && p.target.track == r.target.track &&
          (r.when == When::AtFrame) == (p.when == When::AtFrame) &&
          (r.when == When::AtFrame ? r.frame == p.frame : a.at == due))
        cancelSlot(i);
    }
  if (d.pendingCount == maxRequests) return report(Status::Full, r.id);
  d.pending[d.pendingCount++] = {r, r.when == When::AtFrame ? -1 : due};
  return report(Status::Queued, r.id);
}
Result Sequencer::process(Frame end, const InputEvent *data, size_t n) {
  if (end < d.now || (n && !data)) return bad();
  for (size_t i = 0; i < n; ++i)
    if (data[i].frame < d.now || data[i].frame >= end || (i && data[i - 1].frame > data[i].frame) ||
        !valid(data[i].midi) || !valid(data[i].track) || data[i].input > Input::Clock)
      return bad();
  Result result;
  for (size_t i = 0; i < n; i++) {
    advance(data[i].frame - d.now);
    auto a = input(data[i].input, data[i].midi, data[i].track);
    if (!a) result = a;
  }
  advance(end - d.now);
  return result;
}
Result Sequencer::input(Input port, Midi msg, int tr) {
  if (!valid(tr) || !valid(msg)) return bad();
  // A Song Position Pointer replaces the unserved score boundary, just like
  // a direct seek. Do not dispatch the old downbeat on the way out.
  if (port == Input::Clock && msg.status == 242) return seek((msg.a + msg.b * 128) * step);
  // Arm the recorder and switch slots before taking a key on the downbeat.
  // Leave the actual pattern and arp emission to cycle(), after live input.
  if (d.pendingCount) applyDue();
  switch (port) {
  case Input::Record:
    return record(msg);
  case Input::Echo:
    if (msg.on())
      hit(tr, msg, Port::Playback, step * unit, id(), true);
    else if (!msg.off())
      send(tr, msg, Port::Playback, 0);
    break;
  case Input::Monitor:
    send(tr, msg, Port::Direct, 0, true);
    break;
  case Input::Arp:
    held(msg, tr);
    break;
  case Input::Clock:
    switch (msg.status) {
    case 248:
      pulse();
      break;
    case 250:
      stop();
      play();
      break;
    case 251:
      play();
      break;
    case 252:
      stopTransport(false); // Continue resumes this location. Start rewinds.
      break;
    default:
      return bad();
    }
    break;
  default:
    return bad();
  }
  return {};
}
} // namespace mini
