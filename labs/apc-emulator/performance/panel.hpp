#pragma once
#include "controls.hpp"
#include "music.hpp"

namespace live {
#ifdef APC_R110
using PanelBank = Storage<2>;
#else
using PanelBank = Storage<8>;
#endif
struct Standalone : PanelBank {
  Music m;
#ifdef APC_R135
  static constexpr bool libraryControls = true;
  uint32_t libraryLights() const {
    return m.library.mail.lamps.load(std::memory_order_relaxed);
  }
#else
  static constexpr bool libraryControls = false;
#endif
  bool hasLibrary() const { return libraryControls; }
};
struct Panel : Controls<Standalone> {};
} // namespace live
