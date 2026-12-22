#pragma once
#ifdef NDEBUG
#error This rehearsal requires active assertions
#endif
#include "cues.hpp"
#include "r15/tape.hpp"
#include "r25/sound.hpp"
#include "r68/drums.hpp"
#include <algorithm>
#include <cassert>
#include <variant>

namespace reel {
constexpr unsigned block = 48, pages = 400, frames = pages * tape::Frames, blocks = frames / block;
static_assert(frames == 192000 && mini::bar * 2 == frames * 120 && tape::Frames == 10 * block);
using Frame = tape::Stereo;
struct Rhythm {
  apc::map::Drums kit;
  print25::Voice bass;
};
struct Keys {
  print25::Voice key[4];
};
using Rack = std::variant<std::monostate, Rhythm, Keys>;

// One reusable rack, one active pattern. Playback is clocked even when
// the rack is empty. The tape never sends its material back to this sink.
struct Band {
  mini::Sequencer clock;
  Rack rack;
  mini::Output events[12]{};
  unsigned n = 0, layer = 0, peak = 0, attacks = 0;
  static void dispatch(void *context, const mini::Output &o) {
    auto &b = *static_cast<Band *>(context);
    assert(b.layer && b.n < 12 && o.port == mini::Port::Playback);
    b.events[b.n++] = o;
  }
  Band() {
    clock.attach({this, dispatch});
    assert(clock.tempo(120000) && clock.pattern({0, 0}, {mini::bar * 2}));
    clock.play();
  }
  void install(unsigned part) {
    assert(!layer && clock.rows() == 0 && clock.transport().frame % frames == 0);
    layer = part;
    peak = attacks = 0;
    auto strike = [&](unsigned at, unsigned gate, int key, int vel, int lane) {
      assert(at + gate < frames &&
             clock.add({0, 0}, {at * 120, gate * 120, mini::Midi::note(key, vel, lane)}));
    };
    if (part == 1) {
      rack.emplace<Rhythm>();
      for (unsigned bar : {0u, 96000u}) {
        for (int i : {0, 6, 8, 11})
          strike(bar + i * 6000, 1800, 36, i == 0 ? 112 : 87, 0);
        for (int i : {4, 12})
          strike(bar + i * 6000, 1800, 38, 86, 1);
        for (int i = 0; i < 16; i += 2)
          strike(bar + i * 6000 + (i % 4 ? 576 : 0), 900, 42, i % 4 ? 68 : 34, 2);
        for (int i : {0, 3, 7, 10, 12, 15}) {
          const int key = i == 12 ? 38 : (bar ? 43 : 38) + (i == 7 ? 7 : i == 15 ? 12 : 0);
          strike(bar + i * 6000, i == 15 ? 3250 : 8600, key, i == 12 ? 90 : 101, 3);
        }
      }
    } else {
      rack.emplace<Keys>();
      if (part == 2) {
        // Resolve with the A3 C4 E4 stack from R25 rows 8–10 at 168000.
        constexpr int chords[][4] = {
            {53, 57, 60, 64}, {53, 57, 62, 65}, {55, 58, 62, 65}, {57, 60, 64, 0}};
        unsigned j = 0;
        for (unsigned at : {6000u, 54720u, 102000u, unsigned(resolveAt)}) {
          for (int i = 0; i < 4; i++)
            if (chords[j][i])
              strike(at, j == 3 ? 12240 : 21000, chords[j][i], j == 3 ? 72 : 62 + i * 4, i);
          j++;
        }
      } else {
        assert(part == 3);
        constexpr int keys[] = {76, 74, 69, 72, 76, 81, 79, 74, 77, 76, 72, 69};
        constexpr unsigned at[] = {6000,  20417,  30000,  42720,  54000,  72000,
                                   96000, 108417, 126000, 138720, 150000, 168000};
        for (int i = 0; i < 12; i++)
          strike(at[i], i % 3 ? 5640 : 9480, keys[i], i % 3 ? 67 : 88, i % 4);
      }
    }
    assert(clock.request({mini::Op::Launch, {0, 0}, mini::When::Now}));
  }
  void message(mini::Midi m) {
    unsigned lane = m.status & 15;
    assert(lane < 4);
    if (m.on()) attacks++;
    if (layer == 1 && lane < 3) {
      if (m.on()) assert(std::get<Rhythm>(rack).kit.hit(0, lane, m.b));
      return;
    }
    auto &v = layer == 1 ? std::get<Rhythm>(rack).bass : std::get<Keys>(rack).key[lane];
    assert(!v.down || m.off());
    if (m.on()) {
      v = {};
      v.strike(m, layer == 1 ? 2 : 0, mini::Port::Playback,
               layer == 2 ? print25::Felt : print25::Glass);
    } else {
      assert(v.down && v.note.a == m.a);
      v.down = false;
    }
  }
  Frame sample(unsigned f) {
    int l = 0, r = 0;
    unsigned sounding = 0;
    if (layer == 1) {
      auto &b = std::get<Rhythm>(rack);
      int drum = b.kit.sample();
      for (auto &v : b.kit.voices)
        sounding += !!v.level;
      int low = int(b.bass.tick(0) * 18000);
      sounding += b.bass.level > .000012f;
      l = low + drum * 3 / 4;
      r = low + drum * 2 / 3;
    } else {
      auto &p = std::get<Keys>(rack);
      for (int i = 0; i < 4; i++) {
        auto &v = p.key[i];
        if (v.level < .000012f && !v.down) continue;
        float x = v.tick(.38f);
        const int pan = (layer == 2 ? 35 : 65) + (i % 2 ? 13 : -13);
        l += int(x * (100 - pan) * 124);
        r += int(x * pan * 124);
        ++sounding;
      }
    }
    peak = std::max(peak, sounding);
    // Each new input has its own tiny edge fade. Old tape never fades again.
    int gain = int(std::min({f * 10, frames - 1 - f, 480u}));
    assert(std::abs(l) < 32768 && std::abs(r) < 32768);
    return {int16_t(l * gain / 480), int16_t(r * gain / 480)};
  }
  void render(Frame *dst) {
    auto start = clock.transport().frame;
    n = 0;
    clock.advance(block);
    if (!layer) {
      assert(!n && !clock.rows() && rack.index() == 0);
      std::fill_n(dst, block, Frame{});
      return;
    }
    unsigned next = 0;
    for (unsigned i = 0; i < block; i++) {
      while (next < n && events[next].frame == start + i)
        message(events[next++].midi);
      dst[i] = sample(start % frames + i);
    }
    assert(next == n && !clock.stats().overflow && !clock.stats().late);
  }
  void unload() {
    assert(!clock.voices() && !clock.scheduled() && clock.clear({0, 0}));
    rack.emplace<std::monostate>();
    layer = 0;
    assert(!clock.rows() && !clock.pending() && clock.transport().frame % frames == 0);
  }
};
} // namespace reel
