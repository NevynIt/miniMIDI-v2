#include "route.hpp"
#include "analysis.hpp"
#include <cassert>
#include <cstdio>
#include <limits>

using namespace inspect;
static Analysis viewer;
static Take take;
static Engine engine;

void windows() {
  Window<8, 2> w{};
  Signals s{1, 2, 3, 4, 3, 4, 5, 6, 7, 8};
  assert(!w.finish());
  assert(!w.arm({0, 0, Link::Echo, Lane::Pan, Port::All}));
  assert(!w.arm({0, 9, Link::Echo, Lane::Pan, Port::All}));
  assert(!w.arm({UINT32_MAX - 2, 4, Link::Echo, Lane::Pan, Port::All}));
  assert(!w.arm({0, 4, Link::Count, Lane::Pan, Port::All}));
  Selection q{17, 4, Link::Echo, Lane::Pan, Port::Score};
  assert(w.arm(q) && !w.arm(q));
  w.record({16, 16, Port::Score, 0, 0x90, 60, 42});
  w.sample(16, s);
  w.record({17, 15, Port::Control, 0, 0xb0, 1, 0});
  for (uint8_t i = 0; i < 3; ++i)
    w.record({17, 17, Port::Score, i, 0x90, 60, 42});
  for (unsigned i = 17; i < 21; ++i)
    w.sample(i, s);
  w.record({21, 21, Port::Score, 1, 0x90, 60, 1});
  for (unsigned i = 21; i < 1000; ++i)
    w.sample(i, {});
  assert(w.finish() && w.written == 4 && w.used == 2 && w.lost == 1);
  assert(w.events[0].order == 0 && w.events[1].order == 1);
  assert(w.points[0].dry == 2 && w.points[3].wet == 3 && w.points[1].read == 8);
  assert(w.arm(q));
  w.sample(17, s);
  w.sample(19, s);
  assert(!w.finish() && w.phase == Phase::Gap && !w.lost);
  assert(w.arm(q));
  w.sample(17, s);
  w.sample(17, s);
  assert(!w.finish() && w.phase == Phase::Gap);
  assert(w.arm(q));
  w.sample(17, s);
  assert(!w.finish()); // short source
  assert(w.arm({UINT32_MAX - 1, 1, Link::Mix, Lane::Colour, Port::All}));
  w.sample(UINT32_MAX - 1, s);
  assert(w.finish() && w.points[0].target == 5 && w.points[0].read == 6);
}

void meter() {
  assert(!viewer.measure(take));
  const Signals silent{};
  for (unsigned n = 64; n <= 8192; n *= 2) {
    assert(take.arm({0, n, Link::Mix, Lane::Colour, Port::All}));
    for (unsigned i = 0; i < n; ++i) {
      auto s = silent;
      s.bypass = int16_t(std::round(16384 * std::sin(Tau * 7 * i / n)));
      s.mix = (i & 1) ? 4096 : -4096;
      s.mixRaw = s.mix;
      take.sample(i, s);
    }
    assert(viewer.measure(take));
    auto &m = viewer.summary;
    assert(m.dry.peakBin == 7 && m.wet.peakBin == n / 2);
    assert(std::abs(m.dry.rms - 16384 / std::sqrt(2.0)) < 0.5);
    assert(m.wet.rms == 4096 && !m.clips);
    assert(std::abs(viewer.amplitude[0][7] - 0.5) < 0.00002);
    assert(std::abs(viewer.amplitude[1][n / 2] - 0.125) < 0.00001);
  }
  assert(take.arm({0, 256, Link::Mix, Lane::Colour, Port::All}));
  for (unsigned i = 0; i < 256; ++i) {
    auto s = silent;
    s.bypass = 16384;
    s.mixRaw = i == 0 ? 32767 : i == 1 ? 32768 : i == 2 ? -32769 : -32768;
    s.mix = mm::pcm(s.mixRaw);
    take.sample(i, s);
  }
  assert(viewer.measure(take));
  assert(viewer.amplitude[0][0] == 0.5);
  assert(viewer.summary.wet.rails == 256 && viewer.summary.clips == 2);
  assert(viewer.summary.firstClip == 1 && viewer.summary.wet.peak == 32768);
  assert(take.arm({0, 64, Link::Mix, Lane::Colour, Port::All}));
  for (unsigned i = 0; i < 64; ++i)
    take.sample(i, silent);
  assert(viewer.measure(take) && !viewer.summary.dry.rms && viewer.summary.firstClip == -1);
  for (unsigned k = 0; k <= 32; ++k)
    assert(!viewer.amplitude[0][k] && !viewer.amplitude[1][k]);
}

// Independent contiguous render of the score. No wire, rolling history, tags or delay ring.
void reference() {
  static int16_t synth[Duration];
  mm::Synth b;
  for (unsigned k = 0; k < mm::Slots; ++k) {
    b.apply(k, mm::schedule(k));
    b.render(synth + k * Block);
  }
  auto shifted = [](unsigned f, unsigned n) { return f < n ? 0 : int(synth[f - n]); };
  for (Link link : {Link::Echo, Link::Transport}) {
    engine.reset(4, false);
    unsigned total = 0, events = 0;
    while (total < Duration) {
      unsigned length = Duration - total > 8192 ? 8192 : Duration - total;
      assert(take.arm({total, length, link, Lane::Pan, Port::All}));
      for (unsigned j = 0; j < length; j += Block)
        engine.step(&take);
      assert(take.finish() && !take.lost);
      for (unsigned i = 0; i < length; ++i) {
        const unsigned f = total + i;
        const int dry = shifted(f, 192);
        const int wet = dry + shifted(f, 12192) * 9 / 16;
        const auto p = take.points[i];
        if (link == Link::Echo)
          assert(p.dry == dry && p.wet == mm::pcm(wet) && p.raw == wet);
        else
          assert(p.dry == shifted(f, 96) && p.wet == dry);
      }
      for (unsigned i = 0; i < take.used; ++i) {
        auto e = take.events[i];
        assert(e.frame >= total && e.frame < total + length);
        const unsigned offsets[] = {0, 0, 96, 192, 0, 12192};
        assert(e.frame - e.origin == offsets[unsigned(e.port)]);
        if (i)
          assert(e.frame >= take.events[i - 1].frame);
        if (e.port != Port::Control) {
          auto batch = mm::schedule(e.origin / 32);
          assert(e.order < batch.count);
          auto message = batch.messages[e.order];
          assert(e.status == message.status && e.key == message.key && e.value == message.velocity);
        }
      }
      events += take.used;
      total += length;
    }
    assert(events == 48 * 4 + sizeof moves / sizeof *moves);
  }
}
void boundaries() {
  for (unsigned port = 0; port < unsigned(Port::Count); ++port) {
    engine.reset(4, false);
    constexpr unsigned first = 103200;
    assert(take.arm({first, 192, Link::Mix, Lane::Pan, Port(port)}));
    while (engine.rig.slot * Block < first + 224)
      engine.step(&take);
    assert(take.finish());
    const unsigned counts[]{5, 2, 2, 0, 1, 0};
    assert(take.used == counts[port]);
    if (port == 0 || port == 1) {
      assert(take.events[0].frame == first && take.events[0].status == 0x80);
      assert(take.events[1].frame == first && take.events[1].status == 0x90);
    }
  }
  // With and without an observer, clipping and dropped events never change the sink.
  static Engine baseline;
  engine.reset(4, true);
  baseline.reset(4, true);
  assert(take.arm({174977, 4096, Link::Mix, Lane::Colour, Port::All}));
  while (engine.rig.slot * Block < 180000) {
    engine.step(&take);
    baseline.step(nullptr);
    assert(!std::memcmp(engine.sink, baseline.sink, sizeof(engine.sink)));
  }
  assert(take.finish() && take.used == 64 && take.lost == 48);
  assert(take.points[175607 - 174977].target == take.points[175607 - 174977].read);
  assert(take.points[175608 - 174977].target != take.points[175608 - 174977].read);
  assert(take.points[175847 - 174977].target == take.points[175847 - 174977].read);
}

int main() {
  windows();
  meter();
  reference();
  boundaries();
  std::printf("Window %zu B, reduced %zu B, fixture %zu B, viewer %zu B. All route tests passed.\n",
              sizeof(Take), sizeof(Window<2048>), sizeof(Engine), sizeof(Analysis));
}
