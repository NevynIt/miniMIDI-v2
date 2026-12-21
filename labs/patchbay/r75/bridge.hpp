#pragma once
#include "../r06/group.hpp"
#include "instrument.hpp"

#ifndef PATCHBAY_FIXED16
#error "Build Patchbay and the receiver together with PATCHBAY_FIXED16"
#endif

namespace unison {
// Simulated transport binding for one engine. Two logical players, one C,
// two possible physical paths, one selected return. The MIDI wire does not
// supply source, serial or generation. Keep that metadata with the packet.
using namespace patchbay;
constexpr unsigned Frames = 32, MaxPackets = 8;
enum class Edit : uint32_t {
  None,
  Move,
  Detach,
  Attach,
  Panic,
  Resume,
  Back,
  Reject,
  Boost,
  Clean
};
enum class Input : uint32_t { Send, Arrival, Drop, Queue };
constexpr uint32_t Queued = 15;
struct Outcome {
  uint32_t result, gates;
};

struct Bridge {
  // Optional ordering at the instrument input. The original R75 binding
  // delivers directly. The graph and R48 voice owner are common to both.
  struct Ingress {
    virtual void reset() = 0;
    virtual void start(Bridge &, uint32_t slot, unsigned source,
                       const r48::Binding &previous) = 0;
    virtual uint32_t receive(Bridge &, const r48::Packet &) = 0;
    virtual void finish(Bridge &) = 0;
  };
  explicit Bridge(Engine &engine, Ingress *ingress = nullptr);
  Bridge(const Bridge &) = delete;
  Bridge &operator=(const Bridge &) = delete;

  // Serialized control owner. Prepare before the desired slot. A failure
  // leaves both the applied graph and the instrument identity unchanged.
  Error edit(Edit change);
  Error begin(uint32_t slot, const AudioValue *bed);
  Error send(Input op, r48::Packet packet, uint32_t due = 0);
  Error render();

  // Accept one validated packet at the logical instrument.
  uint32_t accept(const r48::Packet &packet);
  const r48::Owners &owners() const { return receiver; }
  unsigned gates(bool pressed = false) const;
  const Outcome &outcome(unsigned i) const { return packets[i].out; }
  unsigned count() const { return used; }
  unsigned side() const { return e.state({group.fx, group.bus[1]}) == State::live; }
  Id player(unsigned index) const { return players[index]; }
  const glasshouse::Group &ports() const { return group; }
  Id mainOut() const { return main; }
  unsigned attacks = 0, releases = 0, stales = 0, duplicates = 0;

private:
  struct Record {
    r48::Packet packet;
    Input op;
    Id origin;
    bool seen;
    Outcome out;
  };
  Engine &e;
  Ingress *ingress;
  glasshouse::Group group{};
  Id players[2], late[2], bed, main, sum;
  r48::Owners receiver{};
  r48::Piano piano{};
  Record packets[MaxPackets]{};
  unsigned used = 0;
  uint32_t now = 0, deliverAt = 0;
  r48::Packet delayed{};
  bool malformed = false;

  Error stage(Wiring &w, unsigned side, bool boosted);
  void receive();
  static void quiet(void *ctx);
};
} // namespace unison
