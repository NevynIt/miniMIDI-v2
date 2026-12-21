#pragma once
#include "patchbay/engine.hpp"
#include "starter.hpp"
#include "usb-host/inventory.hpp"

namespace stock {
// This example budgets three logical peripherals. A can be any single-cable
// keyboard. B has up to four input cables and the stage synth has two.
using bridge::Byte;
using bridge::Packet;
using bridge::inventory::Hub;
using patchbay::Event;
using patchbay::Id;
constexpr unsigned A = 0, B = 1, Stage = 2, Local = 3, Devices = 3, Sources = 7;
constexpr unsigned first[] = {0, 1, 5, Sources};
constexpr unsigned device(unsigned s) {
  return s < first[B] ? A : (s < first[Stage] ? B : Stage);
}
constexpr unsigned cable(unsigned s) { return s - first[device(s)]; }
constexpr unsigned All = 15;

struct Setup {
  enum Recall { Missing, Saved, Invalid } recall{};
  Byte destinations[Sources]{}; // bits A, B, Stage and Soft Keys
  Byte outCable[Devices]{};
  bool mute{};
  unsigned mask(unsigned source) const {
    // One cable per peer, never send a musical event back to its own device.
    return (recall == Saved ? destinations[source] : All) &
           ~(1u << device(source));
  }
};

enum class Why : Byte { Music, Unplug, Rejoin, Panic };
using Deliver = void (*)(void *, unsigned dest, unsigned src, const Event &,
                         Why);
struct Wire {
  // These belong to the transport adapter. Cable edits are still silent.
  struct Press {
    Byte src, ch, note;
  };
  Press keys[48]{};
  unsigned count{};
  Byte pedal[16]{}; // last CC64 writer, one-based. MIDI OUT has no source ID.
  bool track(unsigned src, const Event &e);
};

struct Endpoint {
  Id port;
  uint32_t lease{};
};

// One application object, booted once per selected performance. The host
// supplies logical bindings, R79 streams and a nonblocking output callback.
class Rig {
public:
  Rig(Hub &, Setup, Deliver, void *);
  Rig(const Rig &) = delete;
  Rig &operator=(const Rig &) = delete;
  bool attach(unsigned slot, uint32_t epoch);
  bool detach(unsigned slot);
  bool begin(unsigned frames);
  bool receive(unsigned source, uint32_t lease, Packet packet, Byte offset);
  bool finish();
  void panic();
  void resume() { graph.resume(); }
  void mute(bool on) { muted = on; }
  bool isMuted() const { return muted; }
  const int32_t *pcm() const { return graph.block(monitor).pcm; }
  patchbay::State state(unsigned src, unsigned dest) const;
  Hub &hub;
  const Setup setup;
  patchbay::Engine graph;
  starter::Keys<starter::Shared> keys{};
  Endpoint input[Sources]{}, output[Devices]{};
  uint32_t epoch[Devices]{};
  unsigned overloads{};

private:
  Deliver deliver;
  void *context;
  Wire wires[Devices]{};
  Id local, audio, monitor;
  bool dirty = true, muted;
  unsigned received{};
  void render();
  void clear(unsigned dest, unsigned owner, Why why);
};
} // namespace stock
