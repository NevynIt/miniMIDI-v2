#pragma once
#include "dsp/rack.hpp"
#include "engine.hpp"

// Standalone performance driver. Only the DSP core touches the score, panel
// and delay line. The rack itself remains playable without this demo score.
namespace engine::tide {
using dsp::Event;
static_assert(frames == 64 && rate == 48000 && channels == 2);
constexpr unsigned ticks = 96; // 96 blocks per sixteenth, 128 ms
constexpr int tap = ticks * frames;
constexpr unsigned capacity = maxEvents + 4;
static_assert(capacity <= dsp::Rack::MaxEvents);
struct Bar {
  uint8_t root; // MIDI input, two semitones below the sounding root
  bool minor;
  uint8_t accent;
};
// Eight bars. The first and fifth bars change a held third in opposite
// directions.
constexpr Bar score[] = {{48, false, 105}, {45, true, 94},  {41, false, 109},
                         {43, false, 91},  {48, true, 103}, {51, false, 90},
                         {46, false, 106}, {43, true, 98}};
struct Panel {
  uint8_t depth, colour, tail, space, volume, minor;
};
struct Player {
  Panel panel;
  bool running, feedback;
  unsigned phase = 0, cursor = 0, filled = 0;
  int root, high;
  int16_t delay[2 * tap]{};
  uint8_t sounding[128]{};

  void reset() {
    // Initialise on boot, leaving the 24 KiB delay in zero-initialised SRAM.
    panel = {32, 32, 84, 76, 97, 0};
    running = true;
    feedback = false;
    phase = cursor = filled = 0;
    root = high = -1;
    std::fill_n(sounding, 128, 0);
  }

  void observe(const dsp::Message &m) {
    if (m.attack())
      sounding[m.data1] = m.channel();
    if (m.release())
      sounding[m.data1] = 0;
  }

  // Return controller state on MIDI channel 16 only if the host requests it.
  template <class Send>
  unsigned input(Events input, dsp::Rack &rack, Event *list, Send send) {
    unsigned used = 0;
    bool refresh = false, change = false;
    auto reply = [&](int cc, int value) {
      if (feedback)
        send(0xbf, cc, value);
    };
    auto note = [&](int &held, int key = -1, int velocity = 0) {
      if (held >= 0)
        list[used++] = {0, Event::Off, 1, 1, held, 0};
      held = key;
      if (key >= 0)
        list[used++] = {0, Event::On, 1, 1, key, velocity};
    };
    auto handoff = [&] {
      if (!running)
        return;
      running = false;
      note(root);
      note(high);
      reply(80, 0);
    };
    auto stop = [&] {
      for (int k = 0; k < 128; ++k)
        if (sounding[k]) {
          send(0x80 | (sounding[k] - 1), k, 0);
          sounding[k] = 0;
        }
      rack.reset();
      used = 0;
      root = high = -1;
      phase = filled = cursor = 0;
      running = false;
      change = true;
      refresh = true;
    };
    for (auto m : input) {
      if (m.data1 > 127 || m.data2 > 127 || (m.status >> 4) != m.cin)
        continue;
      if (m.cin == 8 || m.cin == 9) {
        if (m.cin == 9 && m.data2)
          handoff();
        if (!running)
          list[used++] = {
              0,       m.cin == 9 && m.data2 ? Event::On : Event::Off,
              1,       1 + (m.status & 15),
              m.data1, m.data2};
      } else if (m.cin == 11) {
        switch (m.data1) {
        case 119:
          feedback = m.data2 != 0;
          refresh = true;
          break;
        case 120:
        case 123:
          stop();
          break;
        case 80:
          if (m.data2 >= 64) {
            stop();
            running = true;
          } else
            handoff();
          break;
        case 1:
          panel.minor = m.data2;
          change = true;
          break;
        case 74:
          panel.depth = m.data2;
          break;
        case 71:
          panel.colour = m.data2;
          break;
        case 72:
          panel.tail = m.data2;
          break;
        case 91:
          panel.space = m.data2;
          break;
        case 7:
          panel.volume = m.data2;
          break;
        default:
          continue;
        }
        if (m.data1 < 119 && m.data1 != 80)
          reply(m.data1, m.data2);
      }
    }
    if (running) {
      unsigned step = phase / ticks;
      if (phase % ticks == 0) {
        unsigned pos = step % 16, bar = step / 16;
        const auto &b = score[bar];
        if (!pos || (pos == 4 && (bar == 0 || bar == 4))) {
          panel.minor = (b.minor != bool(pos)) ? 127 : 0;
          change = true;
          reply(1, panel.minor);
        }
        switch (pos) {
        case 0:
          note(root, b.root, b.accent);
          break;
        case 2:
          note(high, b.root + 7, 68);
          break;
        case 3:
          note(high);
          break;
        case 6:
          note(root);
          break;
        case 7:
          note(high, b.root + 12, 63);
          break;
        case 8:
          note(high);
          break;
        case 9:
          note(root, b.root, 83);
          break;
        case 11:
          note(root);
          break;
        case 12:
          note(high, b.root + (bar % 2 ? 7 : 12), 75);
          break;
        case 14:
          note(high);
          break;
        default:
          break;
        }
      }
      if (refresh || phase % ticks == 0)
        reply(116, step);
      if (++phase == 128 * ticks)
        phase = 0;
    }
    if (change)
      rack.parts.front().vm->midi(1, panel.minor);
    // Persistent shared cells. The ratio is read on attack, the others every
    // block.
    auto *cells = rack.shared[5].data();
    cells[0] = int16_t(panel.depth * 185);
    cells[1] = int16_t(1 + (panel.colour >> 5));
    cells[2] = int16_t(((127 - panel.tail) * (127 - panel.tail)) >> 8);
    if (refresh && feedback) {
      reply(80, running ? 127 : 0);
      reply(1, panel.minor);
      reply(74, panel.depth);
      reply(71, panel.colour);
      reply(72, panel.tail);
      reply(91, panel.space);
      reply(7, panel.volume);
      reply(117, 0);
      for (int k = 0; k < 128; k++)
        if (sounding[k])
          reply(118, k);
    }
    return used;
  }

  // One 24 KiB ring. Left and right taps land a sixteenth and a dotted
  // sixteenth behind the dry signal. Invalidate old history on stop in O(1).
  void finish(Output out) {
    for (auto &f : out) {
      unsigned l = cursor + tap, r = cursor + tap / 2;
      if (l >= 2 * tap)
        l -= 2 * tap;
      if (r >= 2 * tap)
        r -= 2 * tap;
      int left = filled >= tap ? delay[l] : 0,
          right = filled >= 3 * tap / 2 ? delay[r] : 0;
      int dry = f.sample[0], old = filled == 2 * tap ? delay[cursor] : 0;
      delay[cursor] = dsp::saturate(dry + (old * 7 >> 4));
      f.sample[0] = dsp::saturate(
          ((dry + ((left * panel.space) >> 8)) * panel.volume) >> 7);
      f.sample[1] = dsp::saturate(
          ((dry + ((right * panel.space) >> 8)) * panel.volume) >> 7);
      if (++cursor == 2 * tap)
        cursor = 0;
      if (filled < 2 * tap)
        ++filled;
    }
  }
};
} // namespace engine::tide
