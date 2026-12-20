// Fixed16 numerical markers only. No driver, host playback, media or device I/O.
#include "control.hpp"
#include "fixture.hpp"
#include "group.hpp"
#include "r04/project.hpp"
#include <algorithm>
#include <cassert>
#ifdef NDEBUG
#error "This test runner requires assertions"
#endif
#include <cstdio>
#include <cstring>

namespace {
using namespace patchbay;
constexpr unsigned change = 288000, reconnect = 302400, bassOff = 345600;
enum class Path { straight, jump, pending, recovery };
constexpr const char *names[] = {"straight", "jump", "pending", "recovery"};
void ok(Error result) { assert(result == Error::ok); }

// The sequencer still owns the clock. Copy each callback before returning and
// retain delivery order, including the actual transport tick at a crossed cue.
struct Row {
  mini::Frame frame;
  mini::Tick tick, reached;
  const char *kind;
  unsigned id;
  int target = -1, value = 0, track = -1;
  mini::Port port{};
  mini::Midi midi{};
  sweep::Values controls{};
};
struct Score {
  mini::Sequencer song;
  mini::CueTrack cues;
  Row rows[16]{};
  unsigned count = 0;
  static inline unsigned pos;
  void add(Row r) {
    assert(count < 16);
    rows[count++] = r;
  }
  static void midi(void *context, const mini::Output &m) {
    auto &s = *static_cast<Score *>(context);
    const char *kind = m.midi.on()            ? "on"
                       : m.midi.off()         ? "off"
                       : m.midi.status == 192 ? "pc"
                                              : "cc";
    s.add({m.frame, m.position, s.song.transport().position, kind, m.id, -1, 0, m.track, m.port,
           m.midi});
  }
  static void cue(void *context, const mini::CueOutput &c) {
    static constexpr const char *kinds[] = {"tempo", "instrument", "effect", "routes", "parameter"};
    auto &s = *static_cast<Score *>(context);
    s.add({c.frame, c.at, s.song.transport().position, kinds[unsigned(c.kind)], c.id, c.target,
           c.value});
  }
  Score() {
    pos = 0;
    assert(mini::score::load(song, cues, [](void *out, unsigned n) {
      if (pos + n > sizeof sqc)
        return false;
      std::memcpy(out, sqc + pos, n);
      pos += n;
      return true;
    }));
    assert(pos == sizeof sqc);
    song.attach({this, midi, nullptr, cue});
    song.play();
  }
  void advance(unsigned frame, unsigned width, bool jump) {
    count = 0;
    if (jump && frame == 96000) {
      assert(song.seek(128 * mini::step));
      auto tick = song.transport().position;
      add({frame, tick, tick, "jump", 0});
    }
    assert(song.transport().frame == frame);
    song.advance(width);
  }
};

struct Keys {
  bool held[128]{};
  int count = 0;
  void accept(Event m) {
    if (!m.attack() && !m.release())
      return;
    count += int(m.attack()) - int(held[m.a]);
    held[m.a] = m.attack();
  }
  void print() const {
    bool first = true;
    for (unsigned k = 0; k < 128; ++k)
      if (held[k]) {
        std::printf("%s%u", first ? "" : "+", k);
        first = false;
      }
  }
};

struct Rack {
  Score score;
  Engine e;
  Path path;
  unsigned frame = 0, order = 0;
  int instrument = 0, fx = 0;
  Keys slot, low, guests[2];
  sweep::Hold controls;
  int16_t feedback[maxFrames]{};
  int roomMemory = 0, echoMemory[2]{};
  unsigned calls = 0;
  Id t0, t2, t5, slotIn, bassIn, bell, bassOut, bassSink, tap, wet, seed, loopIn, loopOut, watch;
  Engine::Return ret;
  glasshouse::Group group;

  // Prepared test programs. The slot marks each held key at 256 or 512.
  // Read CC74 at the actual fixed slot input, independently of the guest.
  static void synth(void *ctx, Engine &e) {
    auto &r = *static_cast<Rack *>(ctx);
    auto &in = e.block(r.slotIn);
    unsigned seen = 0, next = 0;
    for (unsigned i = 0; i < e.frames(); ++i) {
      while (next < r.score.count && r.score.rows[next].frame == r.frame + i) {
        auto &a = r.score.rows[next++];
        if (!std::strcmp(a.kind, "parameter")) {
          assert(a.target == sweep::sweepTarget || a.target == sweep::colourTarget);
          r.controls.write({a.frame, r.order + next - 1, int16_t(a.value),
                            a.target == sweep::sweepTarget ? sweep::Sweep : sweep::Colour});
        }
        if (a.track == 0) {
          assert(seen < in.count);
          Event m = in.events[seen++];
          assert(m.offset == i);
          r.slot.accept(m);
          if (m.status == 176 && m.a == 74)
            r.controls.write({a.frame, r.order + next - 1, m.b, sweep::CC74});
        }
        a.controls = r.controls.tick();
      }
      r.feedback[i] = r.controls.tick().feedback;
      e.block(r.group.fx).pcm[i] = r.slot.count * (r.instrument == 10 ? 256 : 512);
    }
    assert(seen == in.count && next == r.score.count);
  }
  static void bass(void *ctx, Engine &e) {
    auto &r = *static_cast<Rack *>(ctx);
    auto &in = e.block(r.bassIn);
    unsigned j = 0;
    for (unsigned i = 0; i < e.frames(); ++i) {
      while (j < in.count && in.events[j].offset == i)
        r.low.accept(in.events[j++]);
      e.block(r.bassOut).pcm[i] = 900 * r.low.count;
    }
  }
  static void room(void *ctx, Block &b, unsigned n, Parameter) {
    auto &last = static_cast<Rack *>(ctx)->roomMemory;
    for (unsigned i = 0; i < n; ++i) {
      int dry = b.pcm[i];
      b.pcm[i] += last / 2;
      last = dry;
    }
  }
  static void echo(void *ctx, Block &b, unsigned n, Parameter) {
    auto &r = *static_cast<Rack *>(ctx);
    for (unsigned i = 0; i < n; ++i) {
      int &last = r.echoMemory[(r.frame + i) % 2];
      b.pcm[i] += last * r.feedback[i] / 10000;
      last = b.pcm[i];
    }
  }
  static void tapA(void *ctx, Engine &e) {
    auto &r = *static_cast<Rack *>(ctx);
    std::copy_n(e.block(r.group.bus[0]).pcm, e.frames(), e.block(r.tap).pcm);
  }
  static void half(void *, Block &b, unsigned n, Parameter) {
    for (unsigned i = 0; i < n; ++i)
      b.pcm[i] /= 2;
  }
  static void doubleEvents(void *ctx, Engine &e) {
    auto &r = *static_cast<Rack *>(ctx);
    auto &in = e.block(r.loopIn);
    for (unsigned j = 0; j < in.count; ++j)
      for (int copy = 0; copy < 2; ++copy)
        e.block(r.loopOut).push(in.events[j]);
  }
  static void quiet(void *ctx) {
    auto &r = *static_cast<Rack *>(ctx);
    ++r.calls;
    r.slot = r.low = r.guests[0] = r.guests[1] = {};
    r.roomMemory = r.echoMemory[0] = r.echoMemory[1] = 0;
  }

  explicit Rack(Path p) : path(p) {
    const auto src = Side::source, dst = Side::sink;
    const auto midi = Kind::midi, audio = Kind::audio;
    auto sequence = e.node(), voice = e.node(synth, this), bassVoice = e.node(bass, this);
    auto a = e.node(tapA, this), sinks = e.node(), storm = e.node(doubleEvents, this);
    t0 = e.port(sequence, src, midi, "track0");
    t2 = e.port(sequence, src, midi, "track2");
    t5 = e.port(sequence, src, midi, "track5");
    slotIn = e.port(voice, dst, midi, "slot1");
    bassIn = e.port(bassVoice, dst, midi, "bass");
    bassOut = e.port(bassVoice, src, audio, "bass marker");
    bassSink = e.port(sinks, dst, audio, "bass probe");
    bell = e.port(sinks, dst, midi, "bell");
    group = {t0,
             e.port(voice, src, audio, "fx1"),
             {e.port(sinks, dst, midi, "guestA"), e.port(sinks, dst, midi, "guestB")},
             {e.port(a, dst, audio, "busA"), e.port(sinks, dst, audio, "busB")}};
    tap = e.port(a, src, audio, "send A");
    ret = e.addReturn(audio, "ring");
    wet = e.port(sinks, dst, audio, "wet");
    seed = e.port(sequence, src, midi, "seed");
    loopIn = e.port(storm, dst, midi, "loop in");
    loopOut = e.port(storm, src, midi, "loop out");
    watch = e.port(sinks, dst, midi, "event counter");
    auto &w = e.edit();
    for (Cable c : {Cable{t0, slotIn},
                    {t2, bassIn},
                    {t5, bell},
                    {bassOut, bassSink},
                    {tap, ret.in},
                    {ret.out, ret.in},
                    {ret.out, wet},
                    {seed, loopIn},
                    {loopOut, watch}})
      ok(w.set(c, true));
    ok(w.chains[ret.out].add({audio, half}));
    if (path == Path::pending)
      ok(w.online(group.guest[1], false));
    ok(e.submit()); // fixed wiring and initial group will share the first begin()
    e.emergency(quiet, this);
  }

  // Prepared selections in glasshouse-1 occur at processing boundaries.
  // Never apply a mid-window route to the earlier part of that window.
  const char *prepare(unsigned width) {
    const char *action = "";
    for (unsigned j = 0; j < score.count; ++j) {
      auto &r = score.rows[j];
      assert(r.frame >= frame && r.frame < frame + width);
      if (r.track >= 0 || !std::strcmp(r.kind, "parameter") || !std::strcmp(r.kind, "tempo"))
        continue;
      assert(r.frame == frame);
      if (!std::strcmp(r.kind, "jump")) {
        action = "jump";
      } else if (!std::strcmp(r.kind, "instrument")) {
        assert(r.target == 1 && (r.value == 10 || r.value == 11));
        instrument = r.value;
      } else if (!std::strcmp(r.kind, "effect")) {
        assert(r.target == 1 && (r.value == 20 || r.value == 21));
        fx = r.value;
      } else {
        assert(!std::strcmp(r.kind, "routes") && r.target == 1);
        assert(j && !std::strcmp(score.rows[j - 1].kind, "effect"));
        auto before = e.stats().revision;
        ok(group.select(e, {Kind::audio, fx == 20 ? room : echo, this}, r.value));
        assert(e.stats().revision == before);
        assert(e.state({t0, group.guest[r.value]}) == State::off);
        action = r.value ? "groupB" : "groupA";
      }
    }
    if (path == Path::pending && frame == reconnect) {
      ok(e.edit().online(group.guest[1], true));
      ok(e.submit());
      action = "online";
    }
    if (path == Path::recovery) {
      const Cable loop{loopOut, loopIn}, send{bassOut, ret.in};
      if (frame == bassOff - 6 * width || frame == bassOff + 2 * width) {
        bool close = frame < bassOff;
        auto &w = e.edit();
        ok(w.set(loop, close));
        ok(w.set(send, close));
        ok(e.submit());
        action = close ? "feedback" : "repair";
      } else if (frame == bassOff + width) {
        assert(e.block(watch).count == maxEvents && e.block(ret.in).pcm[0] > 0);
        assert(guests[0].count == 3 && guests[1].count == 1);
        e.panic();
        assert(e.muted() && calls == 1 && !e.block(watch).count && !e.block(ret.in).pcm[0]);
        action = "panic";
      } else if (frame == 360000 + width) {
        assert(e.muted());
        e.resume();
        action = "resume";
      }
    }
    return action;
  }

  Id source(int track) const {
    assert(track == 0 || track == 2 || track == 5);
    return track == 0 ? t0 : track == 2 ? t2 : t5;
  }
  Event event(const Row &r) const {
    return {uint8_t(r.frame - frame), r.midi.status,  r.midi.a, r.midi.b,
            uint8_t(r.port),          source(r.track)};
  }
  // Match every received byte and offset, then exhaust every MIDI sink even
  // on empty ticks. An edit-generated message has nowhere to hide.
  void deliveries(unsigned width) {
    unsigned consumed[maxPorts]{};
    auto take = [&](Id dst, Event sent) {
      const auto &b = e.block(dst);
      assert(consumed[dst] < b.count);
      Event m = b.events[consumed[dst]++];
      assert(m.origin == sent.origin && m.offset == sent.offset && m.status == sent.status &&
             m.a == sent.a && m.b == sent.b && m.cable == sent.cable);
      return m;
    };
    for (unsigned j = 0; j < score.count; ++j) {
      auto &a = score.rows[j];
      const char *to = "";
      if (a.track >= 0 && !e.muted()) {
        auto m = event(a);
        if (a.track == 0) {
          take(slotIn, m);
          to = "slot1";
          for (unsigned side : {0, 1})
            if (e.state({t0, group.guest[side]}) == State::live) {
              guests[side].accept(take(group.guest[side], m));
              to = side ? "slot1+guestB" : "slot1+guestA";
            }
        } else {
          Id dest = a.track == 2 ? bassIn : bell;
          take(dest, m);
          to = e.portInfo(dest).name;
        }
      }
      std::printf("event,%u,%s,%u,%u,%u,%u,%u,%s,", width, names[unsigned(path)], order++,
                  unsigned(a.frame), unsigned(a.frame - frame), unsigned(a.tick),
                  unsigned(a.reached), a.kind);
      if (a.id)
        std::printf("%u", a.id);
      if (a.target >= 0)
        std::printf(",%d,%d,,,,,,", a.target, a.value);
      else if (a.track >= 0)
        std::printf(",,,%d,%u,%u,%u,%u,%u", a.track, unsigned(a.port), a.midi.status, a.midi.a,
                    a.midi.b, a.midi.source);
      else
        std::printf(",,,,,,,,");
      std::printf(",%s,", to);
      guests[0].print();
      std::printf(",");
      guests[1].print();
      std::printf(",%d,%d,%d\n", a.controls.colour, a.controls.feedback, a.controls.pan);
    }
    for (Id dest : {slotIn, group.guest[0], group.guest[1], bassIn, bell})
      assert(consumed[dest] == e.block(dest).count);
  }
  void observe(const char *action, unsigned width, unsigned startTick) {
    auto state = [&](Id from, Id to) { return e.state({from, to}); };
    auto label = [](State s) {
      static constexpr const char *labels[] = {"off", "live", "delayed", "pending"};
      return labels[unsigned(s)];
    };
    bool b = path != Path::jump && frame >= change;
    bool pending = path == Path::pending && frame < reconnect;
    assert(state(t0, group.guest[0]) == (b ? State::off : State::live));
    assert(state(t0, group.guest[1]) == (!b ? State::off : pending ? State::pending : State::live));
    assert(state(group.fx, group.bus[0]) == (b ? State::off : State::live));
    assert(state(group.fx, group.bus[1]) == (b ? State::live : State::off));
    auto &chain = e.active().chains[group.fx];
    assert(chain.count == 1 && chain.fx[0].apply == (b ? echo : room));
    const auto sample = [&](Id p, unsigned i = 0) { return e.block(p).pcm[i]; };
    for (unsigned i = 0; i < width; ++i) {
      unsigned f = frame + i;
      assert(sample(bassSink, i) == (f >= 264000 && f < bassOff ? 900 : 0));
      assert(sample(group.bus[b], i) == sample(group.fx, i));
      assert(sample(group.bus[!b], i) == 0);
      if (f >= change && f < change + 12 * width)
        assert(sample(wet, i) == (1151 >> ((f - change) / width)));
      if (path == Path::recovery && f >= bassOff + width && f < 374400) {
        // Check the entire mute and the empty interval AFTER Resume.
        for (Id p = 0; p < e.ports(); ++p)
          assert(e.portInfo(p).kind == Kind::midi ? !e.block(p).count : !sample(p, i));
      }
    }
    if (frame == change - width)
      assert(sample(group.bus[0], width - 1) == 1152);
    if (frame == change)
      assert(sample(group.bus[1]) == 2048 && sample(group.bus[1], 2) == 3399);
    const bool tail = frame + width >= change && frame <= change + 11 * width;
    const bool stress =
        path == Path::recovery && frame >= bassOff - 6 * width && frame <= bassOff + 3 * width;
    if (!score.count && !*action && !tail && !stress)
      return;
    std::printf("window,%u,%s,%u,%u,%u,%s,%u,%d,%d,%s,%s,%s,%s,", width, names[unsigned(path)],
                frame / width, frame, startTick, action, e.stats().revision, instrument, fx,
                label(state(t0, group.guest[0])), label(state(t0, group.guest[1])),
                label(state(group.fx, group.bus[0])), label(state(group.fx, group.bus[1])));
    std::printf("%d,%d,%d,%d,%d,%d,%d,%d,%d,%s,%u,%u,%d,", e.original(group.fx).pcm[0],
                sample(group.fx), sample(group.fx, 2), sample(group.bus[0]), sample(group.bus[1]),
                sample(wet), sample(bassSink), e.block(group.guest[0]).count,
                e.block(group.guest[1]).count, label(state(loopOut, loopIn)), e.block(watch).count,
                e.stats().dropped, e.muted());
    guests[0].print();
    std::printf(",");
    guests[1].print();
    std::printf("\n");
  }
  void play(unsigned width) {
    const unsigned end = path == Path::jump ? 144000 : 921600;
    for (frame = 0; frame < end; frame += width) {
      unsigned startTick = unsigned(score.song.transport().position);
      score.advance(frame, width, path == Path::jump);
      const char *action = prepare(width);
      if (path == Path::jump && frame == 96000)
        startTick = unsigned(score.rows[0].tick);
      ok(e.begin(width));
      for (unsigned j = 0; j < score.count; ++j) {
        auto &r = score.rows[j];
        if (r.track >= 0)
          ok(e.send(source(r.track), event(r)));
        if (e.muted()) {
          // Direct controls still run. Suspended musical traffic never reaches the slot.
          if (!std::strcmp(r.kind, "parameter")) {
            assert(r.target == sweep::sweepTarget);
            controls.write({r.frame, order + j, int16_t(r.value), sweep::Sweep});
          }
          r.controls = controls.tick();
        }
      }
      if (path == Path::recovery && frame == bassOff - 6 * width)
        ok(e.send(seed, {0, 144, 61, 1}));
      ok(e.run());
      deliveries(width);
      observe(action, width, startTick);
    }
    assert(e.stats().frames == end && !e.stats().overruns && !e.stats().stale &&
           !e.stats().rejected);
    assert(e.stats().dropped == (path == Path::recovery ? 64u : 0u));
    assert(!e.muted() && !e.delays());
  }
};
// Separate control-only trial. The score switch has three simultaneous
// messages, so also try a completely empty tick and a malformed second leg.
void silentEdits() {
  Engine e;
  auto src = e.node(), dst = e.node();
  auto track = e.port(src, Side::source, Kind::midi, "track");
  auto fx = e.port(src, Side::source, Kind::audio, "fx");
  glasshouse::Group group{
      track,
      fx,
      {e.port(dst, Side::sink, Kind::midi, "A"), e.port(dst, Side::sink, Kind::midi, "B")},
      {e.port(dst, Side::sink, Kind::audio, "A"), e.port(dst, Side::sink, Kind::audio, "B")}};
  const auto tag = [](void *, Block &, unsigned, Parameter) {};
  auto tick = [&](unsigned side) {
    ok(e.begin(48));
    ok(e.run());
    assert(e.active().chains[fx].fx[0].parameter == 20 + int(side));
    assert(e.stats().revision == 1 + side);
    for (unsigned i : {0, 1}) {
      auto expected = i == side ? State::live : State::off;
      assert(e.state({track, group.guest[i]}) == expected && !e.block(group.guest[i]).count);
      assert(e.state({fx, group.bus[i]}) == expected);
    }
  };
  ok(group.select(e, {Kind::audio, tag, nullptr, 20}, 0));
  tick(0);
  auto invalid = group;
  invalid.bus[1] = group.guest[1];
  Insert effect{Kind::audio, tag, nullptr, 21};
  assert(invalid.select(e, effect, 1) == Error::kind);
  tick(0);
  ok(group.select(e, effect, 1));
  assert(e.state({track, group.guest[0]}) == State::live);
  assert(e.state({fx, group.bus[0]}) == State::live);
  tick(1);
}
} // namespace

int main() {
  silentEdits();
  for (unsigned n : {48, 64})
    for (auto path : {Path::straight, Path::jump, Path::pending, Path::recovery})
      Rack(path).play(n);
  return 0;
}
