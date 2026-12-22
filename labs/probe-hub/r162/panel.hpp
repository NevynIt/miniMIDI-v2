#pragma once
#include "display.hpp"
#include "pins.hpp"
namespace hat {
enum class Mode { Off, LinuxStock, LinuxPcm, RpExpander };
enum class Result { Headless, Ready, Conflict, Unavailable, Failed };
template <class Bus> struct Panel {
  Bus bus{};
  Display<Bus> display{};
  Result state = Result::Headless;
  Result start(Mode mode, uint32_t reserved = 0) {
    if (state == Result::Ready || mode == Mode::Off)
      return state;
    if (!bus.supports(mode, reserved))
      return state = Result::Conflict;
    if (!bus.open(mode)) {
      bus.close();
      return state = Result::Unavailable;
    }
    display.phase = display.row = 0;
    display.valid = false;
    return state = Result::Ready;
  }
  void stop(Surface &surface, Frame now) {
    if (state == Result::Ready) {
      surface.lost(now);
      bus.close();
    }
    state = Result::Headless;
  }
  Result tick(Surface &surface, Frame now, uint32_t ms, const State &applied) {
    if (state != Result::Ready)
      return state;
    Byte pressed = 0;
    if (!bus.read(pressed) || !surface.sample(now, pressed, applied) ||
        !display.poll(bus, ms, surface.screen(applied))) {
      stop(surface, now);
      state = Result::Failed;
    }
    return state;
  }
};
} // namespace hat
