#pragma once
#include "night.hpp"
#include "starter.hpp"
#include <algorithm>
#include <optional>
#include <span>

// One clock, engine and sink on desktop, WASM and either Arm target.
// The UART only selects a run and reads the finished memory trace.
namespace trial {
using namespace mini;
enum class Op : uint8_t {
  boot,
  settings,
  midi,
  record,
  read,
  play,
  stop,
  scene,
  one,
  keep,
  move,
  revert
};
struct Action {
  uint32_t frame;
  Op op;
  uint8_t arg[6];
};
struct Case {
  std::span<const Action> actions;
  uint32_t frames;
};
#include "actions.inc"

constexpr unsigned seed = 2166136261u;
inline unsigned digest(unsigned hash, unsigned word) {
  return (hash ^ word) * 16777619u;
}
inline unsigned bytes(unsigned a, unsigned b, unsigned c = 0, unsigned d = 0) {
  return uint8_t(a) | uint8_t(b) << 8 | uint8_t(c) << 16 | unsigned(uint8_t(d)) << 24;
}
inline unsigned pack(Midi m) {
  return bytes(m.status, m.a, m.b, m.source);
}

struct Stats {
  uint32_t magic, serial, run, width, render, frames, words, error;
  uint32_t blocks, misses, firstLate, worst, at, seq, seqAt, seqLate;
  uint32_t regular, regularAt, regularLate, copy, move, load, stack, timer;
  uint32_t pcm, nonzero, peak, clips, active, traceHash, checksum;
};
static_assert(sizeof(Stats) == 31 * 4);
constexpr unsigned maxWords = 5200;
struct Packet {
  Stats s;
  uint32_t words[maxWords];
  void push(unsigned x) {
    if (s.words < maxWords)
      words[s.words++] = x;
    else
      s.error |= 1;
  }
  template <class... T> void add(unsigned tag, Frame f, T... data) {
    if (f >= 0x1000000) s.error |= 2;
    push((tag << 24) | unsigned(f));
    (push(unsigned(data)), ...);
  }
  void seal() {
    s.traceHash = seed;
    for (unsigned i = 0; i < s.words; ++i)
      s.traceHash = digest(s.traceHash, words[i]);
    s.checksum = seed;
    unsigned raw[31];
    std::memcpy(raw, &s, sizeof s);
    for (unsigned i = 0; i < 30; ++i)
      s.checksum = digest(s.checksum, raw[i]);
  }
};

struct Player {
  Sequencer seq;
  CueTrack cues;
  std::optional<night::Deck> deck;
  starter::Keys<starter::Shared> keys{};
  Packet packet;
  Window accepted;
  std::optional<TakeRow> previous;
  unsigned sendMask = 0, start = 0, count = 0;
  bool editing = false;
  dsp::Event queue[24];
  int pcm[64];

  void delivered(const Output &o) {
    auto m = o.midi;
    packet.add(1, o.frame, bytes(o.track, int(o.port)), pack(m));
    if (!packet.s.render) return;
    unsigned kind = m.status & 240;
    if (kind != 128 && kind != 144 && kind != 176) return;
    if (count == std::size(queue) || o.frame < start || o.frame >= start + packet.s.width ||
        (count && Frame(queue[count - 1].frame) + start > o.frame)) {
      packet.s.error |= 4;
      return;
    }
    // Preserve independent track and monitor releases when the ports fan in.
    int source = 1 + m.source + 16 * o.track + (o.port == Port::Direct ? 128 : 0);
    int type = kind == 144 ? dsp::Event::On : kind == 128 ? dsp::Event::Off : dsp::Event::CC;
    queue[count++] = {int(o.frame - start), type, source, 1 + (m.status & 15), m.a, m.b};
  }
  Sink sink() {
    return {this,
            [](void *p, const Output &o) { static_cast<Player *>(p)->delivered(o); },
            [](void *p, Notice n) {
              static_cast<Player *>(p)->packet.add(2, n.frame, n.result.id, n.result.status);
            },
            [](void *p, const CueOutput &o) {
              static_cast<Player *>(p)->packet.add(3, o.frame, o.kind, o.value);
            },
            [](void *p, const PlayedBar &b) {
              static_cast<Player *>(p)->packet.add(4, b.frame, b.position, b.index);
            },
            [](void *p, Frame f) {
              auto &v = *static_cast<Player *>(p);
              v.packet.add(5, f, v.sendMask);
            }};
  }
  void state(Result result) {
    auto a = deck->read();
    auto &t = a.transport;
    auto h = seq.head(1);
    // Record every accepted or rejected command, even individual F8 pulses.
    packet.add(6, t.frame, t.position, t.milliBpm,
               bytes(int(result.status), a.armed.track, t.recorder, a.revision),
               bytes(t.playing, int(t.clock), h.slot, h.pending), result.id);
  }
  template <class Clock> Result act(const Action &cmd, Clock &clock) {
    const auto *a = cmd.arg;
    switch (cmd.op) {
    case Op::boot:
    case Op::read:
      return {};
    case Op::settings: {
      auto r =
          deck->configure({RecordStart(a[0]), int(int8_t(a[1])), int(int8_t(a[2])), a[3], a[4], a[5]});
      sendMask = deck->read().settings.transmit;
      return r;
    }
    case Op::midi:
      return deck->input({a[1], a[2], a[3], a[0]});
    case Op::record:
      return deck->record(night::target);
    case Op::play:
      return deck->play();
    case Op::stop:
      deck->stop();
      return {};
    case Op::scene:
      return deck->scene(a[0]);
    case Op::one:
      return deck->one();
    case Op::keep: {
      editing = true;
      auto before = clock.read();
      auto w = deck->keepEight();
      auto elapsed = (before - clock.read()) & 0xffffff;
      packet.s.copy = std::max<unsigned>(packet.s.copy, elapsed);
      if (w.status == Recovery::Ready) {
        accepted = w;
        previous.reset();
        return {};
      }
      return {w.status == Recovery::TooShort ? Status::TooShort
              : w.status == Recovery::Full   ? Status::Full
                                             : Status::HistoryLost};
    }
    case Op::move:
    case Op::revert: {
      editing = true;
      auto before = clock.read();
      Result result{Status::Invalid};
      auto &k = deck->kept;
      if (cmd.op == Op::revert && previous) {
        result = k.update(previous->id, previous->event);
        previous.reset();
      } else if (cmd.op == Op::move) {
        for (unsigned i = 0; i < k.size(); i++)
          if (k.row(i)->id == a[0]) {
            TakeRow old = *k.row(i);
            Gesture g = old.event;
            g.frame = a[1] + 256 * a[2];
            result = k.update(old.id, g);
            if (result) previous = old;
            break;
          }
      }
      packet.s.move = std::max<unsigned>(packet.s.move, (before - clock.read()) & 0xffffff);
      if (result) {
        for (unsigned i = 0; i < k.size(); i++)
          if (k.row(i)->id == 4) packet.add(7, cmd.frame, k.row(i)->id, k.row(i)->event.frame);
      }
      return result;
    }
    }
    return {Status::Invalid};
  }

  // Extraction happens after the last block. Keep and edit themselves were timed.
  void extract() {
    for (int i = 0; i < seq.rows(); ++i) {
      Row r;
      if (seq.row(i, r) && r.target.track == night::target)
        packet.add(8, 0, r.event.at, pack(r.event.midi), r.pass);
    }
    auto &k = deck->kept;
    if (!k.length()) return;
    auto &o = deck->opening;
    packet.add(9, accepted.begin.frame, k.length(), o.milliBpm);
    for (auto offset : accepted.offsets)
      packet.push(offset);
    for (auto pedal : o.pedal)
      packet.push(pedal);
    for (auto pc : o.program)
      packet.push(pc);
    for (size_t i = 0; i < o.held.count; ++i) {
      auto &h = o.held.keys[i];
      packet.add(10, h.frame, pack(h.midi), bytes(h.track, int(h.port)));
    }
    for (size_t i = 0; i < k.size(); ++i) {
      auto &r = *k.row(i);
      auto &g = r.event;
      packet.add(11, g.frame, r.id, g.tick, bytes(g.track, int(g.port), g.direct ? int(g.kind) : -1),
                 pack(g.message), g.value);
    }
  }

  template <class Clock>
  void run(unsigned id, unsigned width, bool render, unsigned serial, Clock &clock) {
    auto &s = packet.s;
    s = {};
    s.magic = 0x52383301;
    s.serial = serial;
    s.run = id;
    s.width = width;
    s.render = render;
    s.firstLate = 0xffffffff;
    s.pcm = seed;
    const auto &song = cases[id];
    s.frames = song.frames;
    auto list = song.actions;
    deck.reset();
    sendMask = 0;
    previous.reset();
    accepted = {};
    keys.reset();
    clock.mark();
    auto begin = clock.read();
    if (!night::load(seq, cues)) {
      s.error = 8;
      return;
    }
    deck.emplace(seq, night::musical, sink(), list.front().arg[0] != 0);
    s.load = (begin - clock.read()) & 0xffffff;
    unsigned cursor = 0;
    // The last action can be exactly on a boundary. Charge it to its own
    // service interval, without generating any extra score or PCM frames.
    const unsigned budget = width * 125000 / 48;
    for (start = 0; start < s.frames || !list.empty(); start += width) {
      if (start > s.frames) {
        s.error |= 16;
        break;
      }
      const unsigned limit = std::min<unsigned>(start + width, s.frames);
      const unsigned n = limit - start;
      clock.service();
      auto before = clock.read();
      count = 0;
      editing = false;
      while (!list.empty() && list.front().frame < start + width) {
        const auto &a = list.front();
        if (a.frame > cursor) seq.advance(a.frame - cursor);
        cursor = a.frame;
        state(act(a, clock));
        list = list.subspan(1);
      }
      if (limit > cursor) seq.advance(limit - cursor);
      cursor = limit;
      unsigned split = clock.read();
      if (render && n) {
        if (count && unsigned(queue[count - 1].frame) >= n) s.error |= 32;
        keys.render({pcm, n}, {queue, count});
        for (unsigned j = 0; j < n; ++j) {
          auto v = dsp::saturate(pcm[j]);
          s.clips += v != pcm[j];
          pcm[j] = v;
        }
      }
      unsigned after = clock.read();
      clock.check(s);
      // Diagnostic reduction and PCM hash are outside the measured path.
      unsigned seqTime = (before - split) & 0xffffff, total = (before - after) & 0xffffff;
      ++s.blocks;
      if (seqTime > s.seq) {
        s.seq = seqTime;
        s.seqAt = start;
      }
      s.seqLate += seqTime > budget;
      if (total > s.worst) {
        s.worst = total;
        s.at = start;
      }
      if (total > budget) {
        if (!s.misses) s.firstLate = start;
        ++s.misses;
      }
      if (!editing) {
        if (total > s.regular) {
          s.regular = total;
          s.regularAt = start;
        }
        s.regularLate += total > budget;
      }
      if (render)
        for (unsigned j = 0; j < n; ++j) {
          s.pcm = digest(s.pcm, uint16_t(pcm[j]));
          s.peak = std::max<unsigned>(s.peak, unsigned(std::abs(pcm[j])));
          s.nonzero += pcm[j] != 0;
          clock.sample(int16_t(pcm[j]));
        }
    }
    s.active = keys.active();
    extract();
    s.stack = clock.depth();
    packet.seal();
  }
};
inline Player player;
} // namespace trial
