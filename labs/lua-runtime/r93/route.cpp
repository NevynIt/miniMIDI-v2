#include "route.hpp"
#include <cstring>

namespace routing {
using namespace patchbay;
bool Plan::append(Edit e) {
  if (count == capacity || e.frame % period || !e.mask || e.value & ~e.mask) return false;
  if (count ? e.frame <= edits[count - 1].frame : e.frame != 0) return false;
  edits[count++] = e;
  return true;
}
Plan capture(Readback r) {
  Plan p;
  p.append({0, All, r.graph});
  return p;
}
void Recorder::applied(uint32_t frame, uint8_t mask, uint8_t active) {
  if (full) return;
  if (!take.count) first = frame;
  uint32_t at = frame - first;
  if (at > UINT16_MAX || !take.append({uint16_t(at), mask, uint8_t(active & mask)})) full = true;
}
const char *name(Status s) {
  constexpr const char *text[]{"idle", "submitted", "unchanged", "rejected", "busy", "ignored"};
  return text[unsigned(s)];
}
Id Rack::find(const char *text) const {
  for (Id i = 0; i < engine.ports(); ++i)
    if (!std::strcmp(text, engine.portInfo(i).name)) return i;
  __builtin_trap(); // pinned topology
}
Rack::Rack(mm::Station &s)
    : station(s), cue(engine.port(engine.node(), Side::sink, Kind::audio, "Keys cue")), bridge(engine) {
  strip = find("C strip");
  bed = find("Switchback");
  station.routes = this;
}
Rack::~Rack() {
  station.routes = nullptr;
}
uint8_t Rack::graph(const Wiring &w) const {
  auto &g = bridge.ports();
  return (w.find({g.track, g.guest[1]}) >= 0 ? Link : 0) |
         (w.find({strip, bridge.mainOut()}) >= 0 ? Main : 0) | (w.find({strip, cue}) >= 0 ? Cue : 0) |
         (w.find({bed, bridge.mainOut()}) >= 0 ? Bed : 0);
}
Error Rack::stage(Wiring &w, uint8_t value, bool badInsert) {
  const auto &g = bridge.ports();
  // Reuse R75's installed insert tokens locally. Never put addresses in Lua.
  unsigned from = graph(w) & Link, to = value & Link;
  auto drive = w.chains[g.fx].fx[0], fader = w.chains[g.bus[from]].fx[0];
  drive.parameter = fader.parameter = to ? 2 : 1;
  auto rc = g.stage(w, drive, to);
  if (rc != Error::ok) return rc;
  for (auto id : g.bus)
    w.chains[id] = {};
  if (badInsert) fader.kind = Kind::midi; // real validation by Patchbay::submit
  if ((rc = w.chains[g.bus[to]].add(fader)) != Error::ok) return rc;
  if ((rc = w.set({strip, bridge.mainOut()}, value & Main)) != Error::ok) return rc;
  if ((rc = w.set({strip, cue}, value & Cue)) != Error::ok) return rc;
  return w.set({bed, bridge.mainOut()}, value & Bed);
}
Status Rack::apply(Edit edit, bool badInsert) {
  if (!edit.mask || edit.mask > All || (edit.value & ~edit.mask)) return Status::Rejected;
  auto before = graph(engine.requested());
  uint8_t value = (before & ~edit.mask) | edit.value;
  if (before == value && !badInsert) return Status::Unchanged;
  auto rc = stage(engine.edit(), value, badInsert);
  if (rc == Error::ok) rc = engine.submit();
  return rc == Error::ok ? Status::Submitted : Status::Rejected;
}
Status Rack::panel(unsigned note, unsigned velocity, uint32_t frame, const Bank &bank) {
  if ((note != snapshot && note != macro) || velocity > 127) return Status::Ignored;
  unsigned pad = note - snapshot, bit = 1u << pad;
  if (!velocity) {
    buttons &= ~bit;
    return Status::Ignored;
  }
  if (buttons & bit) return Status::Ignored;
  buttons |= bit;
  if (running() || engine.muted()) return Status::Busy;
  if (!bank.pad[pad].count || frame % period) return Status::Rejected;
  playing = bank.pad[pad]; // freeze a short take for this press
  next = 0;
  start = frame;
  return Status::Submitted;
}
Status Rack::due(uint32_t frame, bool badInsert) {
  // Skip past work without chasing missed states. Caller owns the clock.
  while (running() && frame - start > playing.edits[next].frame)
    ++next;
  if (!running() || frame - start != playing.edits[next].frame) return Status::Idle;
  auto edit = playing.edits[next++];
  auto status = apply(edit, badInsert && (edit.mask & Link));
  if (status == Status::Rejected) next = playing.count;
  return status;
}
void Rack::stopped(bool stop) {
  if (!stop) {
    bridge.edit(unison::Edit::Resume);
    return;
  }
  next = playing.count;
  buttons = 0;
  bridge.edit(unison::Edit::Panic);
}
bool Rack::begin(unsigned slot, const AudioValue *backing) {
  return bridge.begin(slot, backing) == Error::ok;
}
bool Rack::send(r48::Packet p, bool inFlight) {
  if (p.source >= 2) return false;
  if (!inFlight) {
    auto &source = bridge.owners().ports[p.source];
    p.path = source.path;
    p.generation = source.generation;
  }
  return bridge.send(inFlight ? unison::Input::Arrival : unison::Input::Send, p) == Error::ok;
}
bool Rack::render() {
  return bridge.render() == Error::ok;
}
bool Rack::aligned() const {
  auto &g = bridge.ports();
  const auto &w = engine.active();
  auto path = bridge.side();
  if (bridge.owners().ports[0].path != path + 1 || w.chains[g.fx].count != 1 ||
      w.chains[g.fx].fx[0].parameter != int(path + 1))
    return false;
  for (unsigned i : {0, 1}) {
    auto expected = path == i ? State::live : State::off;
    if (engine.state({g.track, g.guest[i]}) != expected || engine.state({g.fx, g.bus[i]}) != expected ||
        w.chains[g.bus[i]].count != (path == i))
      return false;
  }
  return w.chains[g.bus[path]].fx[0].parameter == int(path + 1);
}
} // namespace routing
