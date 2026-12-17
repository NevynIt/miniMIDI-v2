#include "patchbay/studio.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace studio {
constexpr float tau = 6.28318530718f;
constexpr const char *names[] = {
    "P-85",     "Sequence", "APC knob", "Pico B",     "Playback", "Detector", "Return 1",
    "Return 1", "Synth 1",  "Synth 2",  "Studio Kit", "Recorder", "External", "TDM send",
    "Synth 1",  "Synth 2",  "Kick",     "Snare",      "Room L",   "Room R",   "Mic",
    "Drone",    "Return 2", "Return 2", "Left",       "Right",    "USB 1",    "USB 2",
    "Detector", "USB 3",    "USB 4",    "Clicks L",   "Clicks R"};
static_assert(sizeof(names) / sizeof(*names) == Jacks);
const char *name(unsigned p) { return p < Jacks ? names[p] : "?"; }
static float phase(float &x, float increment) {
  x += increment;
  x -= std::floor(x);
  return x;
}
static float sine(float p) { return std::sin(tau * p); }
static Event key(uint8_t at, int n, int v, int ch = 0) {
  return {at, uint8_t((v ? 0x90 : 0x80) | ch), uint8_t(n), uint8_t(v)};
}
void Fixture::clear() {
  if (type == Room || type == Echo)
    std::fill_n(ring, 14400, 0.f);
  head = 0;
  low = 0;
}
static void effect(void *data, Block &b, unsigned n, float p) {
  auto &fx = *static_cast<Fixture *>(data);
  int type = fx.type;
  if (type < Gain) {
    Block next;
    next.dropped = b.dropped;
    for (unsigned i = 0; i < b.count; ++i) {
      Event e = b.events[i];
      bool note = e.attack() || e.release();
      if (note && type == Suppress)
        continue;
      if (note && (type == Transpose || type == Harmony)) {
        int root = int(e.a) + int(p);
        for (int delta : {0, 4, 7}) {
          if (root + delta >= 0 && root + delta <= 127) {
            e.a = root + delta;
            next.push(e);
          }
          if (type != Harmony)
            break;
        }
        continue;
      }
      if (e.attack() && type == Velocity)
        e.b = std::clamp(int(e.b * p), 1, 127);
      if (type == Channel && e.status < 0xf0)
        e.status = (e.status & 0xf0) | std::clamp(int(p) - 1, 0, 15);
      next.push(e);
    }
    std::copy_n(next.events, next.count, b.events);
    b.count = next.count;
    b.dropped = next.dropped;
    return;
  }
  for (unsigned i = 0; i < n; ++i) {
    float x = b.pcm[i];
    switch (type) {
    case Gain:
      x *= p;
      break;
    case Invert:
      x = -x;
      break;
    case Filter:
      fx.low += (x - fx.low) * std::clamp(p * p, 0.001f, 1.f);
      x = fx.low;
      break;
    case Drive:
      x = std::tanh(x * p);
      break;
    case Room:
    case Echo: {
      unsigned len = type == Room ? 2741 : 12000;
      float tail = fx.ring[fx.head];
      if (type == Room) {
        tail = .46f * tail + .32f * fx.ring[(fx.head + 977) % len] +
               .22f * fx.ring[(fx.head + 1621) % len];
        fx.low += .45f * (tail - fx.low);
        tail = fx.low;
      }
      fx.ring[fx.head] = x + (type == Room ? .82f : .43f) * tail;
      if (++fx.head >= len)
        fx.head = 0;
      x += p * tail;
      break;
    }
    }
    b.pcm[i] = x;
  }
}
void Instrument::quiet() {
  std::fill_n(voices, 16, Voice{});
  std::fill_n(pedal, 16, false);
  next = 0;
}
void Instrument::midi(Event e) {
  int ch = e.status & 15;
  if ((e.status & 0xf0) == 0xb0) {
    if (e.a == 74)
      tone = e.b / 127.f;
    if (e.a == 120 || e.a == 123)
      quiet();
    if (e.a == 64) {
      pedal[ch] = e.b >= 64;
      if (!pedal[ch])
        for (auto &v : voices)
          if (v.channel == ch && !v.down)
            v.held = false;
    }
  } else if (e.attack()) {
    auto &v = voices[next++ % 16];
    v = Voice{};
    v.key = e.a;
    v.level = e.b * .00135f;
    v.channel = ch;
    v.held = v.down = true;
    v.step = (440.f / rate) * std::exp2((e.a - 69) / 12.f);
  } else if (e.release()) {
    for (auto &v : voices)
      if (v.key == e.a && v.channel == ch && v.down) {
        v.down = false;
        v.held = pedal[ch];
      }
  }
}
void Instrument::render(Engine &engine) {
  const Block &m = engine.block(input);
  auto &o = engine.block(output);
  unsigned ev = 0;
  for (unsigned i = 0; i < engine.frames(); ++i) {
    while (ev < m.count && m.events[ev].offset <= i)
      midi(m.events[ev++]);
    float sum = 0;
    for (auto &v : voices)
      if (v.key >= 0) {
        float p = phase(v.phase, v.step);
        v.env += ((v.held ? v.level : 0) - v.env) * (v.held ? .013f : .00093f);
        float sig = sine(p);
        if (timbre == 0) {
          sig += tone * (.42f * sine(p * 2.002f) + .23f * sine(p * 4));
          v.level *= .999984f;
        }
        if (timbre == 1) {
          sig += tone * (.55f * sine(p * 2) + .32f * sine(p * 3) + .2f * sine(p * 5));
          v.level *= .999859f;
        }
        if (timbre == 2) {
          sig = .68f * sig + .65f * sine(p * 2 + tone * .125f * sine(p * 3));
        }
        if (timbre == 3) {
          sig = .8f * sig + .35f * sine(p * 3) + tone * .18f * sine(p * 5);
          v.level *= .999994f;
        }
        sum += v.env * sig;
        if (v.env < .000003f && (!v.held || v.level < .000003f))
          v.key = -1;
      }
    o.pcm[i] = sum;
  }
}

Panel::Panel() {
  auto &e = engine;
  auto jack = [&](Id node, Id p, Side side, Kind kind) {
    if (e.port(node, side, kind, name(p)) != p)
      std::abort();
  };
  auto src = Side::source, sink = Side::sink;
  auto midi = Kind::midi, audio = Kind::audio;
  for (Id p = Keys; p <= Tape; ++p)
    jack(e.node(), p, src, midi);
  Id detectorNode = e.node([](void *v, Engine &) { static_cast<Panel *>(v)->listen(); }, this);
  jack(detectorNode, Detect, src, midi);
  if (e.addReturn(midi, "Return 1").out != MidiOut)
    std::abort();
  Id ns[2];
  for (int i = 0; i < 2; ++i) {
    auto &s = instrument[i];
    s.input = A + i;
    s.output = VoiceA + i;
    s.timbre = i;
    ns[i] = e.node([](void *v, Engine &m) { static_cast<Instrument *>(v)->render(m); }, &s);
    jack(ns[i], s.input, sink, midi);
  }
  Id drumsNode = e.node([](void *v, Engine &) { static_cast<Panel *>(v)->drums(); }, this);
  jack(drumsNode, Kit, sink, midi);
  for (Id p = Record; p <= Send; ++p)
    jack(e.node(), p, sink, midi);
  for (int i = 0; i < 2; ++i)
    jack(ns[i], VoiceA + i, src, audio);
  for (Id p = Kick; p <= RoomR; ++p)
    jack(drumsNode, p, src, audio);
  jack(e.node(), Mic, src, audio);
  jack(e.node(), Drone, src, audio);
  if (e.addReturn(audio, "Return 2").out != AudioOut)
    std::abort();
  for (Id p = Left; p <= USB2; ++p)
    jack(e.node(), p, sink, audio);
  jack(detectorNode, Follower, sink, audio);
  jack(e.node(), USB3, sink, audio);
  jack(e.node(), USB4, sink, audio);
  Id clicks = e.node(
      [](void *ctx, Engine &e) {
        auto &group = *static_cast<Panel *>(ctx);
        for (unsigned i = 0; i < e.frames(); ++i) {
          unsigned t = (e.stats().frames + i) % 24000;
          float decay = t < 3600 ? float(3600 - t) / 3600 : 0;
          e.block(ClickL).pcm[i] = .22f * decay * sine(220.f * t / rate);
          if (group.stereo)
            e.block(ClickR).pcm[i] = .2f * decay * sine(880.f * t / rate);
        }
      },
      this);
  jack(clicks, ClickL, src, audio);
  jack(clicks, ClickR, src, audio);
  e.emergency([](void *v) { static_cast<Panel *>(v)->resetSound(); }, this);
  const int riff[16] = {60, -1, 67, 72, 64, 67, -1, 74, 57, -1, 64, 69, 55, 62, 67, -1};
  std::copy_n(riff, 16, sceneStep);
  session();
}
void Panel::edit() {
  wiring = &engine.edit();
  wiring->count = 0;
  for (auto &c : wiring->chains)
    c.count = 0;
  std::fill_n(bankKind, Jacks * maxInserts, -1);
}
Error Panel::insert(Id port, int index, int kind, float p, bool bypass) {
  if (!wiring || port >= Jacks || index < 0 || index >= int(maxInserts) || kind < 0 ||
      kind >= FxCount || !std::isfinite(p) || p < -127 || p > 127)
    return Error::chain;
  int idx = port * maxInserts + index;
  if (bankKind[idx] != -1)
    return Error::chain;
  bankKind[idx] = kind;
  return wiring->chains[port].add(
      {kind < Gain ? Kind::midi : Kind::audio, effect, &bank[idx], p, bypass});
}
Error Panel::apply() {
  if (!wiring)
    return Error::busy;
  wiring = nullptr;
  Error e = engine.submit();
  if (e != Error::ok)
    return e;
  for (unsigned i = 0; i < Jacks * maxInserts; ++i)
    if (bank[i].type != bankKind[i]) {
      bank[i].type = bankKind[i];
      bank[i].clear();
    }
  return Error::ok;
}
void Panel::session() {
  edit();
  for (Cable c : {Cable{Keys, A}, Cable{Pattern, B}, Cable{Keys, Record, true}, Cable{Knob, A},
                  Cable{Tape, A}, Cable{VoiceA, Left}, Cable{VoiceA, Right}, Cable{VoiceB, Left},
                  Cable{VoiceB, Right}, Cable{VoiceA, USB1}, Cable{VoiceA, USB2},
                  Cable{VoiceB, USB1}, Cable{VoiceB, USB2}})
    wiring->set(c, true);
  insert(Keys, 0, Harmony, 2.f, false);
  insert(VoiceA, 0, Room, .5f, false);
  insert(USB1, 0, Echo, .42f, false);
  if (apply() != Error::ok)
    std::abort();
}
void Panel::resetSound() {
  for (auto &s : instrument)
    s.quiet();
  for (auto &f : bank)
    if (f.type >= 0)
      f.clear();
  pendingNotes = 0;
  playing = testing = capturing = replaying = stopping = noteOn = false;
  kitLevel[0] = kitLevel[1] = detector = 0;
  std::fill_n(snareMemory, 12000, 0.f);
  snareIndex = 0;
  step = -1;
  sample = rendered = 0;
  for (auto &s : tap)
    s.peak = 0;
}

Error Panel::command(int op, int a, int b, int c) {
  switch (op) {
  case Panic:
    // The simulated external synth has no acknowledgement channel. The rig
    // asks it to go quiet once without routing a fake event into the take.
    if (!engine.active().absent[External])
      ++silenceRequests;
    [[fallthrough]];
  case QuietLocal:
    engine.panic();
    return Error::ok;
  case Resume:
    engine.resume();
    return Error::ok;
  case BlockSize:
    if (a != 48 && a != 64)
      return Error::window;
    size = a;
    return Error::ok;
  case Tone:
    if (a < 0 || a > 1 || b < 0 || b > 3)
      return Error::port;
    if (instrument[a].timbre != b) {
      instrument[a].quiet();
      instrument[a].timbre = b;
    }
    return Error::ok;
  case SetStep:
    if (a < 0 || a >= 16 || b < -1 || b > 127)
      return Error::port;
    sceneStep[a] = b;
    return Error::ok;
  case Tempo:
    bpm = std::clamp(a, 50, 195);
    return Error::ok;
  case Wave:
    clipFrames = std::clamp(a, 0, int(rate * 8));
    clipPosition = 0;
    return Error::ok;
  case Stereo:
    stereo = a != 0;
    return Error::ok;
  case SnareDelay:
    snareSend = std::clamp(a, 0, 100) / 100.f;
    return Error::ok;
  case Erase:
    takeCount = 0;
    capturing = replaying = false;
    return Error::ok;
  default:
    break;
  }
  if (engine.muted())
    return Error::ok;
  switch (op) {
  case Key:
  case Colour:
  case Remote: {
    if (a < 0 || a > 127 || b < 0 || b > 127 || c < 0 || c > 15)
      return Error::port;
    if (pendingNotes >= int(maxEvents)) {
      ++rejectedNotes;
      return Error::capacity;
    }
    destination[pendingNotes] = op == Key ? Keys : op == Colour ? Knob : Peer;
    inject[pendingNotes++] =
        op == Colour ? Event{0, 0xb0, uint8_t(a), uint8_t(b)} : key(0, a, b, c);
    return Error::ok;
  }
  case PlaySteps:
  case Play:
    remainingSteps = op == PlaySteps ? a : -1;
    playing = a != 0;
    stopping = stopping || noteOn;
    frameInStep = 0;
    step = -1;
    return Error::ok;
  case Probe:
    testing = true;
    testPos = 0;
    return Error::ok;
  case Capture:
    if (a) {
      takeCount = 0;
      captureStart = uint32_t(engine.stats().frames);
      replaying = false;
    }
    capturing = a != 0;
    return Error::ok;
  case Replay:
    if (a && !takeCount)
      return Error::window;
    replaying = a != 0;
    capturing = false;
    replayFrame = 0;
    replayIndex = 0;
    return Error::ok;
  default:
    return Error::port;
  }
}
void Panel::generators() {
  unsigned frames = engine.frames();
  for (int i = 0; i < pendingNotes; ++i)
    engine.send(destination[i], inject[i]);
  pendingNotes = 0;
  if (stopping && noteOn) {
    engine.send(Pattern, key(0, lastKey, 0));
    noteOn = false;
  }
  stopping = false;
  if (playing) {
    unsigned length = rate * 15 / bpm;
    for (unsigned i = 0; i < frames; ++i) {
      if (frameInStep >= length) {
        if (noteOn) {
          engine.send(Pattern, key(i, lastKey, 0));
          noteOn = false;
        }
        frameInStep = 0;
      }
      if (frameInStep == 0) {
        if (remainingSteps == 0) {
          playing = false;
          step = -1;
          break;
        }
        if (remainingSteps > 0)
          --remainingSteps;
        step = (step + 1) % 16;
        lastKey = sceneStep[step];
        if (lastKey >= 0) {
          engine.send(Pattern, key(i, lastKey, step % 4 ? 84 : 111));
          noteOn = true;
        }
      }
      if (noteOn && frameInStep >= length * 3 / 4) {
        engine.send(Pattern, key(i, lastKey, 0));
        noteOn = false;
      }
      ++frameInStep;
    }
  }
  if (testing) {
    constexpr unsigned offsets[] = {4, 8, 20, 24, 24, 40, 48};
    const Id sources[] = {Keys, Pattern, Knob, Keys, Keys, Peer, Keys};
    Event tests[] = {key(0, 60, 101), {0, 0xb0, 74, 32}, {0, 0xb0, 74, 96}, key(0, 60, 0),
                     key(0, 60, 101), {0, 0xb0, 74, 48}, key(0, 60, 0)};
    for (unsigned i = 0; i < 7; ++i)
      if (offsets[i] >= testPos && offsets[i] < testPos + frames) {
        tests[i].offset = offsets[i] - testPos;
        engine.send(sources[i], tests[i]);
      }
    testPos += frames;
    testing = testPos < 64;
  }
  if (replaying) {
    while (replayIndex < takeCount && take[replayIndex].time < replayFrame + frames) {
      auto row = take[replayIndex++];
      row.event.offset = row.time - replayFrame;
      engine.send(Tape, row.event);
    }
    replayFrame += frames;
    if (replayIndex == takeCount)
      replaying = false;
  }
  auto &dr = engine.block(Drone), &microphone = engine.block(Mic);
  for (unsigned i = 0; i < frames; ++i) {
    if (engine.active().absent[Drone] == false) {
      float p = phase(dronePhase, 65.4064f / rate);
      dr.pcm[i] = .085f * sine(p) + .036f * sine(p * 3);
    }
    if (clipFrames) {
      microphone.pcm[i] = clip[clipPosition++];
      if (clipPosition >= clipFrames)
        clipPosition = 0;
    } else {
      unsigned at = uint32_t(engine.stats().frames + i) % 48000;
      float envelope = at < 6000                   ? float(6000 - at) / 6000
                       : at >= 18000 && at < 30000 ? float(30000 - at) / 12000
                                                   : 0;
      float p = phase(wavePhase, 146.83f / rate);
      microphone.pcm[i] = envelope * (.2f * sine(p) + .09f * sine(p * 3));
    }
  }
}
void Panel::listen() {
  auto &a = engine.block(Follower);
  auto &d = engine.block(Detect);
  for (unsigned i = 0; i < engine.frames(); ++i) {
    float x = std::abs(a.pcm[i]);
    bool high = detector > .035f;
    detector = std::max(x, detector * .9994f);
    if (high != (detector > .035f)) {
      Event e = key(i, 36, high ? 0 : 96);
      e.origin = Detect;
      d.push(e);
    }
  }
}
void Panel::drums() {
  const auto &m = engine.block(Kit);
  unsigned j = 0;
  for (unsigned i = 0; i < engine.frames(); ++i) {
    while (j < m.count && m.events[j].offset <= i) {
      auto e = m.events[j++];
      if (!e.attack())
        continue;
      unsigned s = e.a % 12 == 0 || e.a % 12 == 5 ? 0 : 1;
      kitLevel[s] = e.b * .0024f;
      if (!s)
        kitPhase = 0;
    }
    noise = noise * 1664525u + 1013904223u;
    float k = kitLevel[0] * sine(phase(kitPhase, (47 + kitLevel[0] * 330) / rate));
    float s = kitLevel[1] * (float(noise >> 8) / 8388608 - 1);
    kitLevel[0] *= .99957f;
    kitLevel[1] *= .99917f;
    if (kitLevel[0] < 1e-8f)
      kitLevel[0] = 0;
    if (kitLevel[1] < 1e-8f)
      kitLevel[1] = 0;
    float delayed = snareMemory[snareIndex];
    snareMemory[snareIndex] = s;
    snareIndex = (snareIndex + 1) % 12000;
    s += delayed * snareSend;
    engine.block(Kick).pcm[i] = k;
    engine.block(Snare).pcm[i] = s;
    engine.block(RoomL).pcm[i] = k * .43f + s * .25f;
    engine.block(RoomR).pcm[i] = k * .25f + s * .43f;
  }
}
void Panel::inspect() {
  unsigned base = uint32_t(engine.stats().frames) - engine.frames();
  for (Id p = 0; p < Jacks; ++p) {
    const auto &b = engine.block(p);
    auto &meter = tap[p];
    meter.peak *= engine.portInfo(p).kind == Kind::midi ? .988f : .977f;
    if (meter.peak < .00001f)
      meter.peak = 0;
    if (engine.portInfo(p).kind == Kind::midi) {
      meter.events += b.count;
      if (b.count)
        meter.peak = 1;
      for (unsigned j = 0; j < b.count; ++j) {
        auto event = b.events[j];
        Entry entry{base + event.offset, p, event};
        history[historyCount++ % 512] = entry;
        if (p == Record && capturing) {
          entry.time -= captureStart;
          take[takeCount++] = entry;
          if (takeCount == 4096)
            capturing = false;
        }
      }
    } else
      for (unsigned i = 0; i < engine.frames(); ++i)
        meter.peak = std::max(meter.peak, std::abs(b.pcm[i]));
  }
}
void Panel::tick() {
  engine.begin(size);
  if (!engine.muted())
    generators();
  engine.run();
  inspect();
}
void Panel::render(unsigned frames) {
  if (frames > 128)
    return;
  for (unsigned i = 0; i < frames; ++i) {
    if (sample == rendered) {
      tick();
      sample = 0;
      rendered = engine.frames();
    }
    for (unsigned k = 0; k < 6; ++k) {
      float v = engine.block(k < 4 ? Left + k : USB3 + k - 4).pcm[sample];
      stream[k][i] = std::isfinite(v) ? v : 0.f;
    }
    ++sample;
  }
}
} // namespace studio
