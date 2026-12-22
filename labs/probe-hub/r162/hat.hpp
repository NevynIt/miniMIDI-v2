#pragma once
#include <cstdint>

namespace hat {
using Frame = uint64_t;
using Byte = uint8_t;
enum Key : Byte {
  K1 = 1,
  K2 = 2,
  K3 = 4,
  Up = 8,
  Down = 16,
  Left = 32,
  Right = 64,
  Center = 128
};
enum View : Byte { Play, Channel, Steps, Overview };
enum Kind : Byte { Midi, Sound, Transport, Panic, EditBegin, EditEnd };
struct Action {
  Frame frame;
  Kind kind;
  // MIDI bytes, boolean request in a, or zero-based lane/clip/step.
  Byte a = 0, b = 0, c = 0;
};
using Send = bool (*)(void *, Action);
struct State {
  // Set by the player. Step is the applied head, independent of the edit
  // cursor.
  bool sound = false, running = false, panic = false;
  Byte step = 0, lane = 0, clip = 0, steps = 32;
  uint16_t bpm = 120;
  uint32_t hits = 0;
  uint16_t routes[16]{}; // bit i = cable i+1, 0 = disconnected
  uint16_t enabled = 0;
  // Admission failure or player status in short uppercase ASCII.
  char message[19]{};
};
struct Screen {
  State state;
  View view;
  Byte channel, note, cursor, first, pressed;
  bool held;
};

// One instance per attachment. All calls on the player's serialized event
// thread.
class Surface {
  void *context;
  Send send;
  Frame now = 0, changed[8]{};
  uint32_t debounce;
  Byte raw = 0, stable = 0;
  bool armed = false, holding = false;
  Action off{};
  Byte selected = 0, pitch = 60, manual = 0;
  View page = Play;
  void release() {
    if (!holding)
      return;
    holding = false;
    off.frame = now;
    if (!send(context, off))
      send(context, {now, Panic});
  }
  Byte cursor(const State &s) const {
    return s.steps && s.steps <= 32 ? (s.running ? s.step : manual) % s.steps
                                    : 0;
  }
  void press(const State &s) {
    Action on{now, Midi, Byte(0x90 | selected), pitch, 100};
    if (page == Steps || page == Overview) {
      if (!s.steps || s.steps > 32)
        return;
      on = {now, EditBegin, s.lane, s.clip, cursor(s)};
    } else if (page == Channel || !s.sound || s.panic)
      return;
    if (!send(context, on))
      return;
    holding = true;
    off = on;
    if (on.kind == Midi) {
      off.a -= 16;
      off.c = 0;
    } else
      off.kind = EditEnd;
  }

public:
  Surface(uint32_t rate, Send callback, void *user)
      : context(user), send(callback), debounce((rate + 99) / 100) {}
  Screen screen(const State &s) const {
    Byte pos = cursor(s);
    return {s,      page,   selected,
            pitch,  pos,    Byte(page == Steps ? pos / 4 * 4 : 0),
            stable, holding};
  }
  void lost(Frame t) {
    if (t > now)
      now = t;
    release();
    stable = raw = 0;
    armed = false;
  }
  bool sample(Frame t, Byte mask, const State &s) {
    if (t < now)
      return false;
    now = t;
    if (!armed) { // no phantom press on boot or reconnection with keys held
      if (mask || raw)
        changed[0] = t;
      raw = mask;
      armed = !mask && t - changed[0] >= debounce;
      return true;
    }
    Byte old = stable;
    for (int i = 0; i < 8; i++) {
      int k = 1 << i;
      if ((raw ^ mask) & k)
        changed[i] = now;
      if (now - changed[i] >= debounce)
        stable = (stable & ~k) | (mask & k);
    }
    raw = mask;
    Byte down = stable & ~old;
    if ((stable | old) & K3) {
      release();
      if (down & K3)
        send(context, {now, Panic});
      return true;
    }
    if (!(stable & Center) ||
        (holding && off.kind == Midi && (!s.sound || s.panic)))
      release();
    if (down & K1) {
      release();
      send(context, {now, Sound, Byte(!s.sound)});
      return true;
    }
    if (down & K2) {
      send(context, {now, Transport, Byte(!s.running)});
      return true;
    }
    page = View((page + 4 + bool(down & Down) - bool(down & Up)) % 4);
    int delta = int(bool(down & Right)) - int(bool(down & Left));
    if (page == Play) {
      int next = pitch + delta;
      if (next >= 0 && next <= 127)
        pitch = Byte(next);
    } else if (page == Channel)
      selected = (selected + 16 + delta) % 16;
    else if (!s.running && s.steps && s.steps <= 32 && delta)
      manual = (manual + s.steps + delta) % s.steps;
    if (down & Center)
      press(s);
    return true;
  }
};
} // namespace hat
