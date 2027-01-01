#include "song.hpp"

namespace song {
struct Player : mm::Module<Player> {
  int init() {
    stop();
    state()[Trim] = 127;
    int rc = prepare(state(), file<0>(), file<1>());
    state()[Ready] = rc ? rc : 1;
    return rc;
  }

  int service() {
    result(state()[Position]);  // Expose the next score frame without advancing.
    int ready = state()[Ready];
    return ready == 1 ? 0 : ready < 0 ? ready : NotReady;
  }

  int stop() {
    i32* s = state();
    s[Playing] = s[Position] = s[NextEvent] = 0;
    s[Key] = s[Velocity] = s[Phase] = s[Step] = 0;
    s[Volume] = 127;
    auto out = audio<1>();
    for (u32 i = 0; i < mm::frames; ++i) out[i] = mm::Sample{};
    publish();
    return 0;
  }

  int command(i32 code, i32 value) {
    if (code == 1 && value == 0) return stop();
    int rc = service();
    if (rc) return rc;
    if (code == 1 && value == 1) {
      stop();
      state()[Playing] = 1;
    } else if (code == 7 && value >= 0 && value <= 127) {
      state()[Trim] = value;
    } else {
      return InvalidControl;
    }
    return 0;
  }

  int process() {
    if (!state()[Playing]) {
      stop();  // Clear a fresh output window even when stopped.
      return service();
    }
    Batch batch;
    sequence(state(), batch);
    render(state(), batch, audio<1>());
    publish();
    return 0;
  }

  void publish() {
    auto notes = midi<0>();
    for (u32 i = 0; i < mm::keys; ++i) notes[i] = 0;
    i32* s = state();
    if (s[Velocity]) notes[s[Key]] = static_cast<u8>(s[Velocity]);
    leds(s[Velocity] ? 1 : 0);
    result(s[Position]);
  }
};
}
MM_EXPORT(song::Player)
