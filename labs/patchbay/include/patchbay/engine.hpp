#pragma once
#include <cstddef>
#include <cstdint>

namespace patchbay {
using Id = uint8_t;
// The Fixed16 build uses Q1.15 sources and outputs. Carry a wide sum between
// the mono cables and inserts so an attenuating insert can recover headroom.
#ifdef PATCHBAY_FIXED16
using AudioValue = int32_t;
using Parameter = int16_t;
#else
using AudioValue = float;
using Parameter = float;
#endif
constexpr Id none = 255;
constexpr unsigned maxNodes = 28, maxPorts = 44, maxRoutes = 96, maxInserts = 4, maxFrames = 64,
                   maxEvents = 32, maxDelays = 12;
enum class Kind : uint8_t { midi, audio };
enum class Side : uint8_t { source, sink };
enum class State : uint8_t { off, live, delayed, pending };
enum class Error : uint8_t { ok, port, direction, kind, capacity, chain, window, stale, busy };
const char *message(Error code);

// One short MIDI message. Time is relative to the beginning of the current
// tick. Preserve sender identity and USB cable number independently.
struct Event {
  uint8_t offset = 0, status = 0, a = 0, b = 0, cable = 0, origin = none;
  bool attack() const { return (status & 0xf0) == 0x90 && b != 0; }
  bool release() const { return (status & 0xf0) == 0x80 || ((status & 0xf0) == 0x90 && !b); }
};
struct Block {
  // A port holds exactly one signal type. Start its payload once when
  // assigned. Only a reused delay cell can subsequently change type.
  union {
    Event events[maxEvents];
    AudioValue pcm[maxFrames];
  };
  Block() : events{} {}
  struct Audio {};
  explicit Block(Audio) : pcm{}, kind(Kind::audio) {}
  Kind kind = Kind::midi;
  void prepare(Kind type);
  uint16_t count = 0;
  uint32_t dropped = 0;
  bool push(Event event);
  void clear(Kind kind, unsigned frames);
};
class Engine;
using Run = void (*)(void *context, Engine &engine);
using Apply = void (*)(void *context, Block &block, unsigned frames, Parameter parameter);
struct Insert {
  Kind kind{};
  Apply apply = nullptr;
  void *context = nullptr;
  Parameter parameter = 0;
  bool bypass = false;
};
struct Chain {
  Insert fx[maxInserts]{};
  Id count = 0;
  Error add(Insert effect);
  Error move(unsigned index, unsigned to);
  Error remove(unsigned index);
};
struct Port {
  const char *name = nullptr;
  Kind kind{};
  Side side{};
  Id owner = none;
};
struct Cable {
  Id from = none, to = none;
  bool original = false;
  bool same(const Cable &b) const { return from == b.from && to == b.to && original == b.original; }
};
struct Wiring {
  Cable cables[maxRoutes]{};
  uint8_t count = 0;
  Chain chains[maxPorts]{};
  bool absent[maxPorts]{};
  uint32_t generation[maxPorts]{};
  int find(Cable c) const;
  Error set(Cable c, bool on);
  Error online(Id port, bool available);
};
struct Stats {
  uint64_t ticks = 0, frames = 0;
  uint32_t revision = 0, rejected = 0, overruns = 0, dropped = 0, stale = 0;
  uint32_t copies = 0, merged = 0;
  uint16_t highWater = 0;
};

// Single owner. Serialize commands and begin()/run() on the rendering thread.
// Node names, callbacks and their contexts must outlive the engine.
class Engine {
public:
  Engine();
  Id node(Run run = nullptr, void *context = nullptr);
  Id port(Id owner, Side side, Kind kind, const char *name);
  struct Return {
    Id in = none, out = none;
  };
  Return addReturn(Kind kind, const char *name);
  unsigned ports() const { return portCount; }
  unsigned nodes() const { return nodeCount; }
  const Port &portInfo(Id p) const { return ports_[p]; }
  // An editable copy of the last accepted graph. submit validates the whole
  // request and publishes it at the next begin, including during Panic.
  Wiring &edit();
  Error submit();
  const Wiring &requested() const;
  const Wiring &active() const;
  State state(Cable c, bool preview = false) const;
  unsigned delays() const;
  unsigned frames() const { return length; }
  const Stats &stats() const { return metrics; }
  bool muted() const { return silenced; }
  void emergency(void (*handler)(void *), void *user) {
    quiet = handler;
    quietContext = user;
  }
  void panic();
  void resume();
  // begin opens the input window, then inject external sources before run.
  // Read all ports until the next begin. Audio uses mono samples.
  Error begin(unsigned frames);
  Error send(Id source, Event event);
  Error send(Id source, Event event, uint32_t generation);
  Error audio(Id source, const AudioValue *pcm, uint32_t generation);
  Error run();
  Block &block(Id p) { return live[p]; }
  const Block &block(Id p) const { return live[p]; }
  const Block &original(Id p) const {
    return (active().chains[p].count || plans[current].saveRaw[p]) ? raw[p] : live[p];
  }
  uint32_t calls(Id owner) const { return units[owner].calls; }
  uint32_t effectCalls(Id p) const { return applications[p]; }

private:
  struct Unit {
    Run run = nullptr;
    void *user = nullptr;
    Id first = none, in = none, out = none, memory = none;
    uint32_t calls = 0;
  };
  struct Plan {
    Wiring wire;
    Id order[maxNodes]{}, delay[maxRoutes]{}, next[maxRoutes]{}, head[maxPorts]{};
    bool saveRaw[maxPorts]{};
    uint8_t delayCount = 0;
  };
  Error compile(Plan &plan);
  void activate();
  void flush();
  void process(Id p);
  void collect(Id p);
  void copy(Block &to, const Block &from, Kind kind);
  void sum(Block &to, const Block &from, Kind kind);
  Id previousDelay(Cable cable, const Wiring &w) const;
  const Block &source(Cable c) const { return c.original ? raw[c.from] : live[c.from]; }
  Unit units[maxNodes]{};
  Port ports_[maxPorts]{};
  Id nextPort[maxPorts]{};
  unsigned portCount = 0, nodeCount = 0, returnCount = 0, length = 0;
  uint32_t applications[maxPorts]{};
  Block live[maxPorts]{}, raw[maxPorts]{}, history[maxDelays]{};
  Wiring draft;
  Plan plans[3]{};
  Id current = 0, pending = none;
  bool silenced = false, open = false, started = false;
  Stats metrics;
  void (*quiet)(void *) = nullptr;
  void *quietContext = nullptr;
};
} // namespace patchbay
