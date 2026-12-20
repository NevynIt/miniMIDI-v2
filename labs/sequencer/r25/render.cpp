// Forward only. Both drivers pull this C++ renderer in bounded blocks.
#include "sound.hpp"
#include <new>

namespace {
using namespace print25;
constexpr unsigned block = 4096;
using PCM = int16_t[stems + 1][2]; // interleaved stereo pairs, mix first
struct Delivery {
  int32_t frame, id, type, value, source, slot, effect, group, pan, colour, feedback;
  int32_t held, guestA, guestB, pcB, pedal, ringing;
};
static_assert(sizeof(Delivery) == 17 * sizeof(int32_t));

struct Bounce {
  Sound rack;
  Tape tape;
  Frame cursor = 0;
  unsigned sent = 0;
  Delivery trace[capacity];
  PCM scratch[block];
  bool ok = true;

  bool start(unsigned edit) {
    auto &r = rack.state;
    if (edit > 1 || !load(r, tape)) return false;
    if (edit) {
      auto *cue = tape.row(12);
      if (!cue || cue->id != 13 || !cue->event.direct || cue->event.kind != CueKind::Instrument ||
          cue->event.value != Glass)
        return false;
      Gesture changed = cue->event;
      changed.value = Felt;
      if (!tape.update(cue->id, changed)) return false;
    }
    if (!rack.tempo()) return false;
    rack.pan.to = r.pan;
    rack.feedback.to = r.feedback;
    rack.colour.to = r.colour;
    // The saved key onsets are absolute. Age their voices and effect memory
    // under the opening settings without sending a single extra MIDI message.
    Frame at = 0;
    for (size_t i = 0; i < r.keys.count; ++i) {
      const auto &k = r.keys.keys[i];
      if (k.frame < at || k.frame >= cut) return false;
      while (at < k.frame) {
        rack.tick();
        ++at;
      }
      if (!rack.attack(k.midi, k.track, k.port)) return false;
    }
    for (; at < cut; ++at)
      rack.tick();
    return true;
  }
  void send(const TakeRow &row) {
    auto g = row.event;
    g.frame += cut;
    if (sent >= capacity || !rack.accept(g)) {
      ok = false;
      return;
    }
    const auto &r = rack.state;
    int ringing = 0;
    for (unsigned i = 0; i < rack.count; ++i)
      ringing += rack.voices[i].down || rack.voices[i].sustained;
    trace[sent++] = {int(cursor),
                     int(row.id),
                     g.direct ? int(g.kind) : -1,
                     g.value,
                     g.message.source,
                     r.instrument,
                     r.effect,
                     r.group,
                     r.pan,
                     r.colour,
                     r.feedback,
                     int(r.keys.count),
                     int(r.guests[0].count),
                     int(r.guests[1].count),
                     r.pc[1],
                     r.pedal,
                     ringing};
  }
  void write(PCM &frame) {
    const auto s = rack.tick();
    // Five millisecond file edges only. Do not edit the held keys at either end.
    const float gain = 32767.f * .92f * std::min<Frame>({cursor, length - 1 - cursor, 240}) / 240.f;
    for (int c = 0; c < 2; ++c) {
      int total = 0;
      for (int i = 0; i < stems; ++i) {
        const float x = (c ? s.parts[i].r : s.parts[i].l) * gain;
        if (!(x > -32767.5f && x < 32767.5f)) {
          ok = false;
          return;
        }
        frame[i + 1][c] = int16_t(x < 0 ? x - .5f : x + .5f);
        total += frame[i + 1][c];
      }
      if (total < -32768 || total > 32767) ok = false; // never silently limit
      frame[0][c] = int16_t(total);
    }
    ++cursor;
  }
  const PCM *pull(unsigned n) {
    if (!ok || !n || n > block || cursor + n > length) return nullptr;
    const auto first = cursor, end = cursor + n;
    auto advance = [&](Frame until) {
      while (ok && cursor < until)
        write(scratch[cursor - first]);
    };
    tape.visit(first, end, [&](const TakeRow &row) {
      advance(row.event.frame);
      if (ok) send(row);
    });
    advance(end);
    return ok ? scratch : nullptr;
  }
};
Bounce bounce;
} // namespace

extern "C" {
unsigned start_print(unsigned variant) {
  new (&bounce) Bounce{};
  return bounce.start(variant) ? length : 0;
}
const PCM *print_block(unsigned n) {
  return bounce.pull(n);
}
const Delivery *print_trace() {
  return bounce.ok && bounce.cursor == length && bounce.sent == bounce.tape.size() ? bounce.trace
                                                                                   : nullptr;
}
unsigned print_rows() {
  return bounce.sent;
}
unsigned print_bytes() {
  return sizeof(bounce);
}
}

#ifndef __EMSCRIPTEN__
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

// The sinks are stdout for PCM + trace and stderr for measurement only.
int main(int argc, char **argv) {
  if (argc != 3) return 1;
  const unsigned edit = std::atoi(argv[1]), width = std::atoi(argv[2]);
  if (!width || width > block) return 1;
  std::vector<int16_t> pcm(length * sizeof(PCM) / sizeof(int16_t));
  using Clock = std::chrono::steady_clock;
  const auto begin = Clock::now();
  if (start_print(edit) != length) return 2;
  for (Frame offset = 0; offset < length; offset += width) {
    const auto n = std::min<Frame>(width, length - offset);
    const auto *p = print_block(n);
    if (!p) return 3;
    std::memcpy(pcm.data() + offset * 2 * (1 + stems), p, n * sizeof(PCM));
  }
  const auto ms = std::chrono::duration<double, std::milli>(Clock::now() - begin).count();
  const auto *trace = print_trace();
  if (!trace) return 4;
  std::fprintf(stderr, "%.3f %u\n", ms, print_bytes());
  if (std::fwrite(pcm.data(), sizeof(PCM), length, stdout) != length ||
      std::fwrite(trace, sizeof(Delivery), print_rows(), stdout) != print_rows())
    return 5;
}
#endif
