#pragma once
#include "action.h"
#include "mm_comm.h"
#include "p85.hpp"
static_assert(ACTION_VERSION == 1 && MC_VERSION == 1 && FW_FRAMES == 32);
namespace i02 {
constexpr unsigned version = 1;
enum class Result { ok, clock, rejected, offline };
// Single writer per keyboard. Host fans a validated R209 window out by cable.
class Keyboard {
  mc_session session;
  uint8_t cable;
  uint64_t next;
  bool active = false;
  p85::Surface surface;

public:
  Keyboard(mc_session owner, uint8_t port, uint64_t start,
           const p85::Profile &profile, p85::Sink sink, void *context,
           p85::Admit admit = nullptr)
      : session(owner), cable(port), next(start),
        surface(48000, sink, context, admit) {
    active = sink && owner.id && owner.generation && port < 16 &&
             start % 32 == 0 && start < (1ull << 62) &&
             surface.attach(start, profile);
  }
  const p85::Surface &view() const { return surface; }
  Result process(mc_session owner, const mc_window &w) {
    if (!active || session.id != owner.id ||
        session.generation != owner.generation)
      return Result::offline;
    if (w.clock.first != next || w.clock.frames != 32 ||
        w.clock.rate != 48000 || next >= (1ull << 62) || w.count > MC_EVENTS)
      return Result::clock;
    bool ok = true;
    for (unsigned i = 0; i < w.count; i++) {
      const auto &e = w.event[i];
      auto m = e.data;
      auto kind = m.status >> 4;
      if (e.cable == cable && (kind == 8 || kind == 9 || kind == 11))
        ok &= surface.input(next, m.status, m.a, m.b);
    }
    next += 32;
    ok &= surface.advance(next - 1);
    return ok ? Result::ok : Result::rejected;
  }
  void close() {
    if (active)
      surface.detach(next);
    active = false;
  }
  // Last-value projection for a dedicated L03 registry slot. Zero means
  // offline.
  uint32_t value() const {
    if (!active)
      return 0;
    auto &p = surface.profile();
    auto &s = surface.state();
    auto a = p.scene.parts;
    return p.scene.split | s.hand << 7 | s.commands() << 8 | s.sustain << 9 |
           s.drums << 10 | a[0].arp << 11 | a[1].arp << 12 |
           (p.saved != 0) << 13 | a[0].program << 14 | a[1].program << 22;
  }
  action_status publish(action_hub &h, action_peer peer, uint32_t id,
                        uint32_t &seq) const {
    action_state state{};
    if (!action_read(&h, peer, &state))
      return L03_OFFLINE;
    if (seq == UINT32_MAX)
      return L03_EXHAUSTED;
    auto r = action_submit(&h, {peer, seq + 1, state.revision, id, value()});
    if (r == L03_QUEUED)
      ++seq;
    return r;
  }
};
} // namespace i02
