#pragma once
#include "bridge.hpp"
#include "station.hpp"
#include <cstdint>

namespace routing {
using patchbay::Error;
using patchbay::Wiring;
enum Field : uint8_t { Link = 1, Main = 2, Cue = 4, Bed = 8, All = 15 };
constexpr unsigned period = unison::Frames, capacity = 8;
constexpr uint8_t initial = Main | Bed;
constexpr uint8_t snapshot = 24, macro = 25;
struct Edit {
  uint16_t frame = 0;
  uint8_t mask = 0, value = 0;
};
struct Plan {
  Edit edits[capacity]{};
  uint8_t count = 0;
  bool append(Edit e);
};
struct Bank {
  Plan pad[2]{};
};
struct Readback {
  unsigned revision = 0;
  uint8_t graph = 0;
};
struct Recorder {
  Plan take{};
  uint32_t first = 0;
  bool full = false;
  void applied(uint32_t frame, uint8_t mask, uint8_t active);
};
enum class Status { Idle, Submitted, Unchanged, Rejected, Busy, Ignored };
const char *name(Status);
constexpr const char *fields[]{"link", "main", "cue", "bed", nullptr};
std::string exportLua(const Plan &);
const char *compile(mm::Station &, mm::View source, Plan &);
Plan capture(Readback);
void mount(lua_State *);

// One Patchbay, one receiver and one control owner. Serialize calls around
// begin(). The readers never use requested wiring to light their indicators.
class Rack {
  mm::Station &station;
  patchbay::Engine engine;
  patchbay::Id cue, strip, bed;
  unison::Bridge bridge;
  uint8_t buttons = 0;
  Plan playing{};
  uint32_t start = 0;
  unsigned next = 0;
  patchbay::Id find(const char *) const;
  uint8_t graph(const Wiring &) const;
  Error stage(Wiring &, uint8_t, bool);

public:
  explicit Rack(mm::Station &);
  ~Rack();
  Readback read() const { return {engine.stats().revision, graph(engine.active())}; }
  uint8_t requested() const { return graph(engine.requested()); }
  Status apply(Edit, bool badInsert = false);
  Status panel(unsigned note, unsigned velocity, uint32_t frame, const Bank &);
  Status due(uint32_t frame, bool badInsert = false);
  bool running() const { return next < playing.count; }
  void stopped(bool);
  bool begin(unsigned slot, const patchbay::AudioValue *backing = nullptr);
  bool send(r48::Packet, bool inFlight = false);
  bool render();
  bool aligned() const;
  const auto &link() const { return bridge; }
  const auto &stats() const { return engine.stats(); }
  const auto *mainPCM() const { return engine.block(bridge.mainOut()).pcm; }
  const auto *cuePCM() const { return engine.block(cue).pcm; }
  const auto *dryPCM() const { return engine.original(bridge.ports().fx).pcm; }
  const auto *drivePCM() const { return engine.block(bridge.ports().fx).pcm; }
};
} // namespace routing
