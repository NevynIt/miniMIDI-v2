#include "ferry.hpp"
#include "command.hpp"
#include <algorithm>
#include <cstdlib>

namespace ferry {
using namespace patchbay;
namespace {
#include "ferry-tables.inc"
constexpr Map sets[] = {
    // Keys A/B, Call, Reply, Bass, Drums. Audio L/R/Send bits: 1/2/4.
    {{1, 2, 1, 2, 4, 8}, {0, 0, 5, 2, 3, 3, 2}, 94, 0},
    {{1, 2, 2, 1, 4, 8}, {0, 0, 6, 1, 3, 3, 1}, 110, 0},
    {{1, 2, 1, 2, 4, 8}, {0, 0, 4, 5, 3, 0, 2}, 112, 1},
    {{1, 2, 3, 1, 4, 8}, {0, 0, 1, 6, 3, 3, 5}, 86, 0}};
constexpr const char *names[] = {
    "Keys A", "Keys B", "Call",   "Reply",     "Bass",       "Drums",      "Bells", "Strings",
    "Sub",    "Kit",    "MIDI A", "MIDI B",    "Playback L", "Playback R", "Bells", "Strings",
    "Sub",    "Kit",    "Echo",   "Capture L", "Capture R",  "Echo send"};
int16_t sample16(int32_t value) { return int16_t(std::clamp<int32_t>(value, -32768, 32767)); }
int wave(uint32_t p) { return sine[p >> 22]; }
int decay(int v, int bits) { return v - ((v + (1 << bits) - 1) >> bits); }
int mid(int value, int level) { return (value * level) >> 15; }
} // namespace

void Part::note(Event m) {
  if ((m.status >> 4) == 11 && (m.a == 120 || m.a == 123)) {
    for (auto &v : voices)
      v = {};
    std::fill_n(hit, 3, 0);
    return;
  }
  if (m.release()) {
    for (auto &v : voices)
      if (v.key == m.a && v.channel == (m.status & 15))
        v.target = 0;
    return;
  }
  if (!m.attack() || m.a > 127 || m.b > 127)
    return;
  if (in == KitIn) {
    unsigned drum = m.a < 38 ? 0 : m.a < 42 ? 1 : 2;
    hit[drum] = m.b * (drum == 0 ? 76 : drum == 1 ? 52 : 26);
    if (!drum)
      beat = 0;
    return;
  }
  auto &v = voices[in == SubIn ? 0 : next];
  if (++next == 3)
    next = 0;
  v.phase = 0;
  v.key = m.a;
  v.channel = m.status & 15;
  v.step = increments[m.a];
  v.level = 0;
  v.target = m.b * (in == SubIn ? 54 : in == BellIn ? 42 : 40);
}
int16_t Part::sample() {
  if (in == KitIn) {
    int value = 0;
    if (hit[0]) {
      beat += 3800000u + uint32_t(hit[0] * hit[0] >> 2);
      value = mid(wave(beat), hit[0]);
      hit[0] = decay(hit[0], 12);
    }
    if (hit[1] || hit[2]) {
      random ^= random << 13;
      random ^= random >> 17;
      random ^= random << 5;
      int hiss = int(random >> 16) - 32768;
      value += mid(hiss, hit[1] + hit[2]);
      hit[1] = decay(hit[1], 11);
      hit[2] = decay(hit[2], 9);
    }
    return sample16(value);
  }
  int sum = 0;
  for (auto &v : voices) {
    if (!(v.level | v.target))
      continue;
    const uint32_t p = v.phase += v.step;
    if (v.target) {
      v.level += ((v.target - v.level + 31) >> 5);
      v.target = decay(v.target, in == SubIn ? 15 : in == StringIn ? 13 : 14);
    } else
      v.level = decay(v.level, in == BellIn ? 13 : 11);
    int x = wave(p);
    if (in == BellIn)
      x = (x * 3 + wave(3 * p)) / 4 + wave(5 * p) / 8;
    if (in == StringIn)
      x = (x * 3 + wave(2 * p) + wave(4 * p) / 2) / 4;
    if (in == SubIn)
      x = (x * 7 + wave(2 * p)) / 8;
    sum += mid(x, v.level);
  }
  return sample16(sum);
}
void Part::render(void *ctx, Engine &e) {
  auto &part = *static_cast<Part *>(ctx);
  const auto &notes = e.block(part.in);
  auto &out = e.block(part.out);
  unsigned cursor = 0;
  for (unsigned i = 0; i < samples; ++i) {
    while (cursor < notes.count && notes.events[cursor].offset <= i)
      part.note(notes.events[cursor++]);
    out.pcm[i] = part.sample();
  }
}
void Rig::echo(void *ctx, Engine &e) {
  auto &rig = *static_cast<Rig *>(ctx);
  auto &in = e.block(Send), &out = e.block(Wet);
  for (unsigned i = 0; i < samples; ++i) {
    int tap = rig.valid < 18000 ? 0 : rig.delay[rig.head];
    if (rig.valid < 18000)
      ++rig.valid;
    rig.low += (tap - rig.low) >> 2;
    // Decay in the effect. Even the deliberate Wet -> Send loop stays bounded.
    rig.delay[rig.head] = sample16(in.pcm[i] / 2 + rig.low * 3 / 8);
    if (++rig.head == 18000)
      rig.head = 0;
    out.pcm[i] = rig.low * rig.map.mix / 128;
  }
}
void Rig::harmony(void *, Block &block, unsigned, Parameter) {
  unsigned n = block.count;
  for (unsigned i = n; i > 0; --i) {
    auto ev = block.events[i - 1];
    if ((ev.attack() || ev.release()) && ev.a <= 120) {
      ev.a += 7;
      block.push(ev);
    }
  }
}

bool Rig::init() {
  auto &e = engine;
  auto assign = [&](Id node, Id p, Side side, Kind type) {
    return e.port(node, side, type, names[p]) == p;
  };
  Id feed = e.node(), sink = e.node(), node[4];
  for (unsigned i = 0; i < 4; ++i) {
    parts[i].in = BellIn + i;
    parts[i].out = Bell + i;
    node[i] = e.node(Part::render, &parts[i]);
  }
  Id processor = e.node(echo, this);
  for (Id i = 0; i < 6; ++i)
    if (!assign(feed, i, Side::source, Kind::midi))
      return false;
  for (Id i = 0; i < 6; ++i)
    if (!assign(i < 4 ? node[i] : sink, BellIn + i, Side::sink, Kind::midi))
      return false;
  for (Id i = 0; i < 7; ++i)
    if (!assign(i < 2   ? feed
                : i < 6 ? node[i - 2]
                        : processor,
                InputL + i, Side::source, Kind::audio))
      return false;
  for (Id i = 0; i < 3; ++i)
    if (!assign(i == 2 ? processor : sink, Left + i, Side::sink, Kind::audio))
      return false;
  e.emergency([](void *ctx) { static_cast<Rig *>(ctx)->silence(); }, this);
  return route(sets[0]);
}
void Rig::silence() {
  for (auto &part : parts) {
    part.note({0, 0xb0, 120, 0});
    part.next = part.beat = 0;
    part.random = 1;
  }
  head = valid = low = 0;
  peakL = peakR = 0;
  sendRelease = false;
}
void Rig::reset() {
  const bool muted = engine.muted();
  engine.panic();
  if (!muted)
    engine.resume();
}
bool Rig::route(const Map &next) {
  auto &w = engine.edit();
  w.count = 0;
  for (Id i = 0; i < 6; ++i)
    for (Id j = 0; j < 6; ++j)
      if (next.midi[i] & (1 << j))
        if (w.set({i, Id(BellIn + j)}, true) != Error::ok)
          return false;
  for (Id i = 0; i < 7; ++i)
    for (Id j = 0; j < 3; ++j)
      if (next.audio[i] & (1 << j))
        if (w.set({Id(InputL + i), Id(Left + j)}, true) != Error::ok)
          return false;
  w.chains[Call].count = 0;
  if (next.fifth && w.chains[Call].add({Kind::midi, harmony}) != Error::ok)
    return false;
  if (engine.submit() != Error::ok)
    return false;
  map = next;
  return true;
}
bool Rig::edit(Edit change) {
  Map next = map;
  unsigned i = change.row, value = change.value;
  switch (change.op) {
  case Wire:
    if (i >= 6 || value > 63)
      return false;
    next.midi[i] = value;
    break;
  case Audio:
    if (i >= 7 || value > 7)
      return false;
    next.audio[i] = value;
    break;
  case Mix:
    if (value > 127)
      return false;
    // Echo level belongs to the effect. Moving it never rebuilds the graph.
    map.mix = value;
    tour = false;
    return true;
  case Fifth:
    if (value > 1)
      return false;
    next.fifth = value;
    break;
  case Swap:
    for (auto &m : next.audio)
      m = (m & 4) | ((m & 1) << 1) | ((m & 2) >> 1);
    break;
  case Scene:
    if (value >= 4)
      return false;
    scene = value;
    next = sets[scene];
    break;
  case Tour:
    if (value > 1)
      return false;
    tour = value;
    if (!tour)
      return true;
    scene = position / section;
    return route(sets[scene]);
  case Play:
    if (!engine.muted()) {
      if (!value && playing)
        sendRelease = true;
      playing = value;
    }
    return true;
  case Panic:
    engine.panic();
    return true;
  case Resume:
    engine.resume();
    return true;
  default:
    return false;
  }
  if (!route(next)) {
    ++errors;
    return false;
  }
  tour = false;
  return true;
}
void Rig::cue(unsigned step, uint8_t offset, bool release) {
  static constexpr uint8_t chords[][6] = {{38, 62, 65, 69, 72, 76},
                                          {34, 58, 62, 65, 69, 72},
                                          {41, 60, 64, 65, 69, 72},
                                          {36, 60, 64, 67, 72, 74}};
  static constexpr uint8_t lead[] = {1, 0, 3, 0, 0, 4, 0, 5, 0, 0, 3, 0, 2, 0, 0, 0};
  static constexpr uint8_t answer[] = {0, 0, 0, 0, 1, 0, 2, 0, 3, 0, 0, 0, 0, 1, 0, 2};
  static constexpr int8_t low[] = {0, -1, -1, 0, -1, -1, 12, -1, 0, -1, -1, 7, -1, -1, 12, -1};
  unsigned i = step & 15;
  auto c = chords[(step / 16) % 4];
  auto send = [&](Id p, uint8_t pitch, int velocity) {
    engine.send(p,
                {offset, uint8_t(release ? 0x80 : 0x90), pitch, uint8_t(release ? 0 : velocity)});
  };
  if (lead[i])
    send(Call, c[lead[i]], i % 4 ? 81 : 98);
  if (answer[i])
    send(Reply, c[answer[i]] - 12, i % 4 ? 69 : 88);
  if (low[i] >= 0)
    send(Bass, c[0] + low[i], i == 0 ? 102 : 80);
  if (i == 0 || i == 6 || i == 8 || i == 11)
    send(Drums, 36, i == 6 ? 73 : 107);
  if (i == 4 || i == 12)
    send(Drums, 38, 86);
  if (i % 2 == 0 || i == 15)
    send(Drums, 42, i % 4 == 2 ? 84 : 52);
}
void Rig::pattern() {
  auto step = position / stepFrames, within = position % stepFrames;
  if (sendRelease) {
    if (within && within <= 4500)
      cue(step, 0, true);
    sendRelease = false;
  }
  if (!playing)
    return;
  if (within == 0)
    cue(step, 0, false);
  if (within <= 4500 && within + samples > 4500)
    cue(step, 4500 - within, true);
  if (within + samples > stepFrames)
    cue(step + 1, stepFrames - within, false);
  position += samples;
  if (position >= section * 4)
    position = 0;
}
bool Rig::render(const Frame *input, Frame *output, const Event *events, unsigned count,
                 Output midi) {
  if (tour && playing && position / section != scene) {
    scene = position / section;
    if (!route(sets[scene]))
      return false;
  }
  if (engine.begin(samples) != Error::ok)
    return false;
  if (!engine.muted()) {
    if (input)
      for (unsigned i = 0; i < samples; ++i) {
        engine.block(InputL).pcm[i] = input[i].l;
        engine.block(InputR).pcm[i] = input[i].r;
      }
    for (unsigned i = 0; i < count; ++i)
      if (events[i].cable <= 1)
        engine.send(KeysA + events[i].cable, events[i]);
    pattern();
  }
  if (engine.run() != Error::ok)
    return false;
  if (midi)
    for (unsigned i = 0; i < 2; ++i) {
      const auto &b = engine.block(MidiA + i);
      for (unsigned j = 0; j < b.count; ++j)
        midi(i, b.events[j]);
    }
  peakL -= (peakL + 63) >> 6;
  peakR -= (peakR + 63) >> 6;
  const auto &l = engine.block(Left), &r = engine.block(Right);
  for (unsigned i = 0; i < samples; ++i) {
    output[i] = {sample16(l.pcm[i]), sample16(r.pcm[i])};
    peakL = std::max(peakL, unsigned(std::abs(int(output[i].l))));
    peakR = std::max(peakR, unsigned(std::abs(int(output[i].r))));
  }
  return true;
}
Status Rig::status() const {
  return {map,
          scene,
          unsigned(tour),
          unsigned(playing),
          unsigned(engine.muted()),
          position / stepFrames,
          engine.delays(),
          errors,
          engine.stats().dropped,
          engine.stats().revision,
          peakL,
          peakR};
}
bool parse(const char *line, Edit &edit) {
  unsigned args[2]{};
  auto one = [&](const char *command, Op op, unsigned max) {
    if (!mm::match(line, command, args, 1) || args[0] > max)
      return false;
    edit = {op, 0, uint8_t(args[0])};
    return true;
  };
  if (one("scene", Scene, 3) || one("mix", Mix, 127) || one("fifth", Fifth, 1) ||
      one("tour", Tour, 1))
    return true;
  if (mm::match(line, "wire", args, 2) && args[0] < 6 && args[1] < 64)
    edit = {Wire, uint8_t(args[0]), uint8_t(args[1])};
  else if (mm::match(line, "audio", args, 2) && args[0] < 7 && args[1] < 8)
    edit = {Audio, uint8_t(args[0]), uint8_t(args[1])};
  else if (!strcmp(line, "start"))
    edit = {Play, 0, 1};
  else if (!strcmp(line, "halt"))
    edit = {Play, 0, 0};
  else if (!strcmp(line, "panic") || !strcmp(line, "quiet"))
    edit = {Panic};
  else if (!strcmp(line, "resume"))
    edit = {Resume};
  else if (!strcmp(line, "swap"))
    edit = {Swap};
  else
    return false;
  return true;
}
} // namespace ferry
