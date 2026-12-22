#pragma once
#include "../r101/player.hpp"
#include "r104/halo.hpp"
#include <atomic>

namespace r105 {
// One packet in flight. The renderer never touches the peripheral. Both
// copies are protected by release/acquire handoffs, including cancellation.
struct Exchange {
  enum State : unsigned { Empty, Posted, Returned, Failed };
  std::atomic<unsigned> state{};
  halo::Packet packet{};
  void post(const halo::Packet &p) {
    packet = p;
    state.store(Posted, std::memory_order_release);
  }
  template <class Bus> void poll(Bus &bus) {
    if (state.load(std::memory_order_acquire) != Posted)
      return;
    if (!bus.busy())
      bus.start(packet);
    auto status = bus.poll();
    if (status == Bus::Done) {
      packet = bus.rx;
      state.store(Returned, std::memory_order_release);
    } else if (status == Bus::Timeout || status == Bus::Nack)
      state.store(Failed, std::memory_order_release);
  }
};

struct Answer {
  using Music = live::Music;
  Exchange wire;
  halo::Client client;
  halo::Packet pending{}, current{};
  std::atomic<unsigned> enabled{}, bound{}, asked{}, accepted{}, faults{},
      cancelled{}, ons{}, offs{}, keys{}, turnFrames{}, held{}, sounding{};
  unsigned epoch = 0, scene = 0, run = 0, posted = 0, at = 0;
  bool running = false, waiting = false, discarded = false;
  int pitch = -1;
  static constexpr unsigned step = mini::step / 120, bar = 16 * step;
  static_assert(step == 6000 && !(step % r101::block));

  void release(Music &m) {
    if (pitch < 0)
      return;
    m.enqueue(Music::delta, {0, 128, live::byte(pitch), 0});
    pitch = -1;
    ++offs;
  }
  void cancel(Music &m) {
    if (pending.count || current.count || waiting)
      ++cancelled;
    release(m);
    // Purge even long tails, independent of keyboards on the same part.
    m.detachLayer(Music::delta, m.attackSession[Music::delta]);
    current = pending = {};
    client.cancel();
    discarded = waiting;
    ++epoch;
  }
  void post(const halo::Packet &p, uint32_t now) {
    waiting = true;
    discarded = false;
    posted = now;
    wire.post(p);
  }
  void collect(uint32_t now) {
    if (!waiting)
      return;
    auto s = wire.state.load(std::memory_order_acquire);
    if (s == Exchange::Posted)
      return;
    auto p = wire.packet;
    wire.state.store(Exchange::Empty, std::memory_order_release);
    waiting = false;
    if (discarded)
      return;
    bool ok = s == Exchange::Returned;
    if (client.query.kind == halo::Hello) {
      ok = ok && client.bind(p);
    } else {
      auto target = client.query.tag;
      ok = ok && target.epoch == epoch && target.scene == scene &&
           client.receive(p, now) == halo::Accepted &&
           client.take(pending, now);
      if (ok) {
        ++accepted;
        unsigned packed = 0;
        for (unsigned i = 0; i < pending.count; ++i)
          packed |= unsigned(pending.notes[i].key) << (8 * i);
        keys.store(packed);
        turnFrames.store(now - posted);
      }
    }
    if (!ok) {
      ++faults;
      client.disconnect();
      pending = {};
    }
    bound.store(client.boot != 0);
  }
  void ask(Music &m, unsigned nextBar) {
    halo::Note notes[4]{};
    unsigned n = 0;
    for (const auto &v : m.voice)
      if (v.tr == 2 && (v.src == 0 || v.src == Music::direct + 2) &&
          (v.down || v.held) && n < 4)
        notes[n++] = {v.key, live::byte(v.goal / 100), 0, 0};
    if (!n || !client.boot || waiting)
      return;
    if (client.request(epoch, scene, nextBar, m.frames + bar / 2, notes, n)) {
      post(client.query, m.frames);
      ++asked;
    }
  }
  // 120 BPM only. Any other tempo plays the original phrase unaltered.
  void before(Music &m) {
    auto t = m.seq.transport();
    bool active =
        enabled.load() && !m.panic && t.playing && t.milliBpm == 120000;
    if (running && (!active || scene != m.scene || run != t.run)) {
      cancel(m);
      running = false;
    }
    collect(m.frames);
    if (!active)
      return;
    bool first = !running;
    running = true;
    scene = m.scene;
    run = t.run;
    const unsigned phase = (t.position % mini::bar) / 120;
    if ((first || !phase) && !client.boot && !waiting)
      post(client.hello(epoch), m.frames);
    if (phase == bar / 2)
      ask(m, unsigned(t.position / mini::bar) + 1);
    if (phase % step)
      return;
    unsigned tick = phase / step;
    if (pitch >= 0 && (!tick || tick == at))
      release(m);
    if (!phase) {
      current = {};
      if (pending.count) {
        halo::Tag expected{client.boot, epoch, scene,
                           unsigned(t.position / mini::bar), client.seq};
        if (halo::matches(expected, pending.tag) && client.boundary == m.frames)
          current = pending;
        else
          ++cancelled;
        pending = {};
      }
    }
    for (unsigned i = 0; i < current.count; ++i) {
      auto n = current.notes[i];
      if (n.step == tick &&
          m.enqueue(Music::delta, {0, 144, n.key, n.velocity})) {
        pitch = n.key;
        at = n.step + n.length;
        ++ons;
      }
    }
  }
  void meters(const Music &m) {
    unsigned gates = 0, voices = 0;
    for (const auto &v : m.voice) {
      gates += v.held || v.down;
      voices += v.level || v.strike;
    }
    held.store(gates);
    sounding.store(voices + m.attacks.active());
  }
};
} // namespace r105
