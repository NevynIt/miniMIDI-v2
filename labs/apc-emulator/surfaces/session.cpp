// Local instrument for the surface workbench. This adapter has no APC notes,
// button assignments, LED state or page selection. One owner per WASM instance.
#include "patchbay/studio.hpp"
#include "mini/sequencer.hpp"
#include "kit.hpp"
#include "mixer.hpp"
#include "space.hpp"
#include "../r68/drums.hpp"
#include <algorithm>
#include <cassert>
#include <cstring>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
#else
#define API extern "C"
#endif

namespace {
namespace pb = patchbay;
using namespace mini;
constexpr int frames = studio::matrix::frames, maxBlocks = 32;
constexpr int recorder = 5, thru = 6, external = 7;
constexpr int voices = 4;
constexpr const char *sources[] = {"Keys", "Bass", "Chime", "Chord", "Kick",
                                   "Clap", "Hats", "Rim",   "Lead",  "Thru"};
constexpr const char *sinks[] = {"Bass", "Pluck", "Reed", "Pad", "Kit", "Record", "Thru", "Out"};
constexpr int targets[] = {0, 1, 3, 4, 4, 4, 4, 2};

pb::Engine patch;
pb::Id from[10], to[8];
studio::Instrument instrument[voices];
band::Kit kit;
apc::map::Drums preview;
dsp::Space space[2];
uint32_t strips[7];
uint8_t routes[7];
int master = 88;
bool masterMute = false;
float output[2][frames * maxBlocks];
uint16_t peaks[9];
unsigned dropped = 0, delivered[8]{}, sent[10]{};
pb::Block queue[9];
Frame start;
bool advancing = false;

void enqueue(int source, Midi m, unsigned offset = 0) {
  if (!queue[source].push({uint8_t(offset), m.status, m.a, m.b}))
    ++dropped;
}
void sequenceOut(void *, const Output &o) {
  if (o.port == Port::Playback || o.port == Port::Echo)
    enqueue(1 + o.track, o.midi, advancing ? unsigned(o.frame - start) : 0);
}
Sequencer seq({nullptr, sequenceOut});
void process(unsigned bus, int16_t *mono) {
  for (int i = 0; i < frames; ++i)
    mono[i] = space[bus].process(mono[i]);
}

void tick(int base) {
  const auto error = patch.begin(frames);
  assert(error == pb::Error::ok);
  start = seq.transport().frame;
  advancing = true;
  seq.advance(frames);
  advancing = false;
  for (int src = 0; src < 9; ++src) {
    auto &q = queue[src];
    for (unsigned j = 0; j < q.count; ++j)
      if (patch.send(from[src], q.events[j]) != pb::Error::ok)
        ++dropped;
    q.count = 0;
  }
  patch.run();
  for (int i = 0; i < 10; ++i)
    sent[i] += patch.block(from[i]).count;
  for (int i = 0; i < 8; ++i)
    delivered[i] += patch.block(to[i]).count;
  const auto &take = patch.block(to[recorder]);
  for (unsigned i = 0; i < take.count; ++i) {
    const auto &e = take.events[i];
    if (!seq.input(Input::Record, {e.status, e.a, e.b, e.origin}))
      ++dropped;
  }
  int16_t in[5][frames]{}, left[frames], right[frames];
  const int16_t *channels[5] = {in[0], in[1], in[2], in[3], in[4]};
  const auto &drums = patch.block(to[4]);
  unsigned j = 0;
  for (int i = 0; i < frames; ++i) {
    for (int t = 0; t < voices; ++t)
      in[t][i] = dsp::encode(patch.block(instrument[t].output).pcm[i] * .64f);
    while (j < drums.count && drums.events[j].offset <= i) {
      auto e = drums.events[j++];
      if (e.attack())
        kit.hit(e.a, e.b);
    }
    in[4][i] = studio::matrix::pcm(kit.sample() / 2 + preview.sample());
  }
  uint16_t peak[9]{};
  studio::mixBlock(channels, left, right, routes, strips, masterMute ? 0 : master, peak, process);
  for (int i = 0; i < 9; ++i)
    peaks[i] = std::max(peaks[i], peak[i]);
  for (int i = 0; i < frames; ++i) {
    output[0][base + i] = left[i] / 32768.f;
    output[1][base + i] = right[i] / 32768.f;
  }
}

pb::Cable cable(int r, int c) { return {from[r], to[c]}; }
void through(void *, pb::Engine &e) {
  const auto &input = e.block(to[thru]);
  for (unsigned i = 0; i < input.count; ++i)
    e.block(from[9]).push(input.events[i]);
}

// A short original starting set. The same editable sequencer rows play on
// every page. Slots 3–8 are left free for live takes and user patterns.
void song() {
  seq.tempo(112000);
  for (int slot = 0; slot < 2; ++slot) {
    auto note = [slot](int t, int i, int pitch, int vel, int gate) {
      seq.add({t, slot}, {i * step, gate * step / 100, Midi::note(pitch, vel, t + 1)});
    };
    const int root = slot ? 41 : 38;
    for (int i : {0, 3, 6, 8, 11, 14})
      note(0, i, root + (i == 6 ? 12 : i == 11 ? 7 : 0), i % 4 ? 82 : 111, 130);
    const int notes[] = {24, 31, 34, 39, 36, 31, 27, 34};
    for (int i = 0; i < 8; ++i)
      note(1, i * 2 + (slot ? 1 : 0), root + notes[i], 100 - i * 4, i == 7 ? 155 : 83);
    for (int p : {12, 19, 27})
      note(2, 0, root + p, 46, 1180);
    for (int i : {0, 6, 8, 10})
      note(3, i, 36, i % 8 ? 65 : 106, 40);
    for (int i : {4, 12})
      note(4, i, 38, 74, 40);
    for (int i = 0; i < 16; i += 2)
      note(5, i, 42, i % 4 ? 78 : 32, 38);
    for (int i : {7, 15})
      note(6, i, 50, 42, 30);
    if (slot) {
      note(7, 2, 69, 61, 190);
      note(7, 8, 65, 64, 280);
    }
  }
}

struct Step {
  unsigned id;
  int pitch, velocity, gate, chance, count;
};
Step steps[8][16];
int slotsUsed[8][8], takes[8][16];
void inspect() {
  std::memset(steps, 0, sizeof(steps));
  std::memset(slotsUsed, 0, sizeof(slotsUsed));
  std::memset(takes, 0, sizeof(takes));
  int slot[tracks];
  for (int t = 0; t < tracks; ++t)
    slot[t] = seq.head(t).slot;
  Row row;
  for (int i = 0; seq.row(i, row); ++i) {
    const auto &e = row.event;
    if (!e.midi.on())
      continue;
    const auto t = row.target.track;
    ++slotsUsed[t][row.target.slot];
    if (row.target.slot != slot[t] || e.at < 0 || e.at >= bar)
      continue;
    const int cell = int(e.at / step);
    if (!e.gate || row.pass) {
      ++takes[t][cell];
      continue;
    }
    Step &s = steps[t][cell];
    if (!s.count)
      s = {row.id, e.midi.a, e.midi.b, int(e.gate * 100 / step), e.chance, 0};
    ++s.count;
  }
}
} // namespace

API void init() {
  pb::Id players[voices];
  for (int t = 0; t < voices; ++t)
    players[t] = patch.node(
        [](void *ctx, pb::Engine &e) { static_cast<studio::Instrument *>(ctx)->render(e); }, &instrument[t]);
  const auto relay = patch.node(through);
  const auto input = patch.node(), outputNode = patch.node();
  for (int r = 0; r < 10; ++r)
    from[r] = patch.port(r == 9 ? relay : input, pb::Side::source, pb::Kind::midi, sources[r]);
  for (int c = 0; c < 8; ++c)
    to[c] = patch.port(c < 4       ? players[c]
                       : c == thru ? relay
                                   : outputNode,
                       pb::Side::sink, pb::Kind::midi, sinks[c]);
  for (int i = 0; i < voices; ++i) {
    instrument[i].input = studio::Jack(to[i]);
    instrument[i].output = studio::Jack(patch.port(players[i], pb::Side::source, pb::Kind::audio, sinks[i]));
    instrument[i].timbre = i;
    instrument[i].tone = i == 0 ? .27f : .63f;
  }
  auto &w = patch.edit();
  w.set(cable(0, 1), true);
  w.set(cable(0, recorder), true);
  w.online(to[external], false);
  for (int i = 0; i < tracks; ++i)
    w.set(cable(1 + i, targets[i]), true);
  patch.submit();
  const int initial[] = {75, 88, 68, 61, 76, 35, 44};
  const int pan[] = {64, 47, 86, 69, 64, 94, 38};
  for (int i = 0; i < 7; ++i) {
    strips[i] = initial[i] | (pan[i] << 8);
    routes[i] = 3 | (i == 1 ? 4 : 0) | (i == 2 || i == 3 ? 8 : 0);
  }
  space[0].select(1);
  space[1].select(2);
  song();
  tick(0);
}

API float *render(int blocks) {
  if (blocks < 1 || blocks > maxBlocks)
    return nullptr;
  std::fill_n(peaks, 9, 0);
  for (int b = 0; b < blocks; ++b)
    tick(b * frames);
  return output[0];
}
API int keys(int status, int a, int b) {
  if ((status != 0x80 && status != 0x90 && status != 0xb0) || unsigned(a) > 127 || unsigned(b) > 127 ||
      queue[0].count == pb::maxEvents || patch.muted())
    return 0;
  enqueue(0, {uint8_t(status), uint8_t(a), uint8_t(b)});
  return 1;
}
API int route(unsigned r, unsigned c, int enabled) {
  if (r >= 10 || c >= 8)
    return 0;
  return patch.edit().set(cable(r, c), enabled) == pb::Error::ok && patch.submit() == pb::Error::ok;
}
API int online(int available) {
  patch.edit().online(to[external], available);
  return patch.submit() == pb::Error::ok;
}
API int connection(unsigned r, unsigned c) {
  if (r >= 10 || c >= 8)
    return -1;
  auto k = cable(r, c);
  if (patch.state(k, true) != patch.state(k))
    return 4; // awaiting begin()
  return int(patch.state(k));
}
API int changeStrip(unsigned i, int level, int pan, int mute, int mask) {
  if (i > 7 || unsigned(level) > 127 || unsigned(pan) > 127 || unsigned(mask) > 15)
    return 0;
  if (i == 7) {
    master = level;
    masterMute = mute;
    return 1;
  }
  // Returns can only feed later buses. No hidden or discarded connections.
  if ((i == 5 && (mask & 4)) || (i == 6 && (mask & 12)))
    return 0;
  strips[i] = level | (pan << 8) | (bool(mute) << 16);
  routes[i] = mask;
  return 1;
}
API int transport(int command, unsigned track) {
  if (track >= tracks)
    return 0;
  switch (command) {
  case 0:
    seq.stop();
    break;
  case 1:
    if (patch.muted())
      return 0;
    seq.play();
    break;
  case 2:
    if (seq.transport().recorder >= 0)
      seq.endTake();
    else {
      if (patch.muted() || patch.state(cable(0, recorder)) != pb::State::live)
        return 0;
      seq.play();
      return bool(seq.overdub(track));
    }
    break;
  case 3:
    return bool(seq.undo({int(track), seq.head(track).slot}));
  case 4:
    patch.panic();
    // The local synth is silenced directly below. A panic can end more
    // overlapping tails than fit in a normal 32-event patch block. Unhook
    // this local sink while the sequencer clears its voices and queues.
    seq.attach({});
    seq.panic();
    seq.attach({nullptr, sequenceOut});
    for (auto &q : queue)
      q.count = 0;
    for (auto &voice : instrument)
      voice.quiet();
    kit = {};
    preview = {};
    space[0].select(0);
    space[1].select(0);
    break;
  case 5:
    patch.resume();
    space[0].select(1);
    space[1].select(2);
    break;
  default:
    return 0;
  }
  return 1;
}
API int tempo(int bpm) { return bool(seq.tempo(bpm * 1000)); }
// R68 accesses the existing owners. No MIDI button numbers or UI state here.
API int deskControl(unsigned command, unsigned index, unsigned value) {
  if (index >= tracks || value > 127)
    return 0;
  switch (command) {
  case 0:
    seq.pause();
    return 1;
  case 1:
    return bool(seq.request({Op::StopTrack, {int(index), 0}, When::Now}));
  case 2: {
    auto mix = seq.mix(index);
    mix.solo = value != 0;
    return bool(seq.mix(index, mix));
  }
  case 3:
    if (index >= voices)
      return 0;
    instrument[index].tone = value / 127.f;
    return 1;
  case 4:
    if (index > 1 || value > 2 || patch.muted())
      return 0;
    space[index].select(value);
    return 1;
  default:
    return 0;
  }
}
API int deskHit(unsigned bank, unsigned voice, unsigned velocity) {
  return !patch.muted() && preview.hit(bank, voice, velocity);
}
namespace {
void releaseChannel(studio::Instrument &synth, int channel) {
  synth.pedal[channel] = false;
  for (auto &voice : synth.voices)
    if (voice.channel == channel)
      voice.down = voice.held = false;
}
} // namespace
API int deskRoute(unsigned source, unsigned dest, int enabled, int pedal) {
  if (!route(source, dest, enabled))
    return 0;
  // A cut removes the path for the eventual release. Only drop this
  // preview source at that destination. Repatching never replays an attack.
  if (!source && dest < voices) {
    if (enabled)
      instrument[dest].pedal[14] = pedal != 0;
    else
      releaseChannel(instrument[dest], 14);
  }
  return 1;
}
API void deskLost(int guest) {
  for (auto &synth : instrument)
    releaseChannel(synth, guest ? 15 : 14);
}
// Separate channels on the preview instrument let an unrelated controller
// play exactly the same pitch and hold its own pedal. It only monitors.
API int deskMidi(int guest, int status, int note, int value) {
  if (unsigned(note) > 127 || unsigned(value) > 127 || patch.muted() ||
      (status != 0x80 && status != 0x90 && status != 0xb0))
    return 0;
  if (guest) {
    instrument[1].midi({0, uint8_t(status | 15), uint8_t(note), uint8_t(value)});
  } else {
    if (queue[0].count == pb::maxEvents)
      return 0;
    enqueue(0, {uint8_t(status | 14), uint8_t(note), uint8_t(value)});
  }
  return 1;
}
API int deskState(unsigned field, unsigned i) {
  if (i >= tracks)
    return -1;
  switch (field) {
  case 0:
    return seq.transport().paused;
  case 1:
    return seq.head(i).enabled;
  case 2:
    return seq.mix(i).solo;
  case 3:
    return i < voices ? int(instrument[i].tone * 127.f + .5f) : -1;
  case 4:
    return i < 2 ? int(space[i].mode) : -1;
  case 5: {
    int held = 0;
    for (auto &synth : instrument)
      for (auto &voice : synth.voices)
        if (voice.channel == int(i + 14) && voice.held)
          ++held;
    return held;
  }
  case 6:
    return i < 2 && instrument[1].pedal[14 + i];
  default:
    return -1;
  }
}
API int launch(int track, unsigned slot) {
  if (slot >= slots || track < -1 || track >= tracks)
    return 0;
  const auto when = seq.transport().playing ? When::NextBar : When::Now;
  return bool(seq.request({track < 0 ? Op::Scene : Op::Launch, {std::max(0, track), int(slot)}, when}));
}
API int trackMix(unsigned t, int mute, int swing, int transpose) {
  if (t >= tracks)
    return 0;
  auto mix = seq.mix(t);
  mix.mute = mute;
  mix.swing = swing;
  mix.transpose = transpose;
  return bool(seq.mix(t, mix));
}
// Update one authored gate. A chord can be peeled one note at a time.
// Live takes are literal MIDI rows and never targets of a step deletion.
API int writeStep(unsigned t, unsigned slot, unsigned i, unsigned id, int pitch, int velocity, int gate,
                  int chance) {
  if (t >= tracks || slot >= slots || i >= 16 || seq.head(t).slot != int(slot))
    return 0;
  inspect();
  if (steps[t][i].id != id)
    return 0;
  if (pitch < 0)
    return id && bool(seq.erase(id));
  if (pitch > 127 || velocity < 1 || velocity > 127 || gate < 1 || gate > 1600)
    return 0;
  const Event e{i * step, gate * step / 100, Midi::note(pitch, velocity, t + 1), chance};
  return bool(id ? seq.update(id, e) : seq.add({int(t), int(slot)}, e));
}

// A single read, copied synchronously in session.js. Never expose a pointer
// to the sequencer's mutable storage to a page.
API const char *portName(int i) {
  if (i < 0 || i >= 18)
    return "";
  return i < 10 ? sources[i] : sinks[i - 10];
}
API const int *snapshot() {
  static int buffer[2048];
  int *p = buffer;
  inspect();
  auto now = seq.transport();
  *p++ = now.playing;
  *p++ = now.recorder;
  *p++ = now.milliBpm / 1000;
  *p++ = (now.position / step) % 16;
  *p++ = now.position / bar;
  *p++ = patch.muted();
  *p++ = !patch.active().absent[to[external]];
  *p++ = dropped + patch.stats().dropped + seq.stats().overflow;
  for (int r = 0; r < 10; ++r) {
    *p++ = sent[r];
    for (int c = 0; c < 8; ++c)
      *p++ = connection(r, c);
  }
  for (int c = 0; c < 8; ++c)
    *p++ = delivered[c];
  for (int i = 0; i < 8; ++i) {
    const auto v = i < 7 ? strips[i] : unsigned(master | (64 << 8) | (masterMute << 16));
    *p++ = v & 127;
    *p++ = (v >> 8) & 127;
    *p++ = (v >> 16) & 1;
    *p++ = i < 7 ? routes[i] : 0;
    *p++ = i < 7 ? peaks[i] : std::max(peaks[7], peaks[8]);
  }
  for (int t = 0; t < tracks; ++t) {
    const auto h = seq.head(t);
    const auto m = seq.mix(t);
    *p++ = h.slot;
    *p++ = h.pending;
    *p++ = h.position / step;
    *p++ = m.mute;
    *p++ = m.swing;
    *p++ = m.transpose;
    for (int count : slotsUsed[t])
      *p++ = count;
    for (int i = 0; i < 16; ++i) {
      auto s = steps[t][i];
      *p++ = takes[t][i];
      *p++ = s.id;
      *p++ = s.pitch;
      *p++ = s.velocity;
      *p++ = s.gate;
      *p++ = s.chance;
      *p++ = s.count;
    }
  }
  assert(p <= buffer + 2048);
  return buffer;
}
