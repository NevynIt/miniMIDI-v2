#pragma once
#include "audio.hpp"
#include "session.hpp"
#include "sound.hpp"

// One producer on core 0, one renderer on core 1. This clock survives song loads.
// A 64-frame Keys block may start partway through a 48-frame sequencer window.
namespace train {
struct Engine {
  struct Note {
    uint32_t when;
    mini::Midi midi;
    uint8_t track;
  };
  using Events = mm::Ring<Note, 256>;
  Events notes;
  Sound sound;
  mini::Sink midi;
  Session music;
  uint32_t through = 0, written = 0, rendered = 0, overflow = 0;
  mini::Frame start = 0;
  bool ticking = false;
  Note pending{};
  bool held = false;
  static void deliver(void *ctx, const mini::Output &o) {
    if (o.port == mini::Port::Cue) return;
    auto &e = *static_cast<Engine *>(ctx);
    auto when = e.written + (e.ticking ? uint32_t(o.frame - e.start) : 0u);
    Note message{when, o.midi, o.track};
    if (!e.notes.push(&message, 1)) ++e.overflow;
    if (e.midi.send) e.midi.send(e.midi.context, o);
  }
  explicit Engine(mini::Sink output = {}) : midi(output), music({this, deliver}) {}
  void tick() {
    start = music.seq.transport().frame;
    ticking = true;
    music.tick();
    ticking = false;
    written += 48;
    Events::publish(through, written);
  }
  bool ready() const { return Events::read(through) - rendered >= 64; }
  void render(Stereo (&output)[64]) {
    while (held || notes.pop(&pending, 1)) {
      held = int32_t(pending.when - (rendered + 64)) >= 0;
      if (held) break;
      sound.input(pending.track, pending.midi);
    }
    sound.render(output);
    rendered += 64;
  }
};
} // namespace train
