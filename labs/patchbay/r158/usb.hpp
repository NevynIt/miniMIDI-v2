// Optional bridge to R79. Only this include requires its C++20 inventory.
#pragma once
#include "adapters.hpp"
#include "usb-host/inventory.hpp"

namespace r158::usb {
namespace inv = bridge::inventory;
inline Code result(inv::Result r) {
  using R = inv::Result;
  switch (r) {
  case R::Ok:
    return Code::Ok;
  case R::Gone:
    return Code::Stale;
  case R::Occupied:
  case R::Owner:
  case R::Conflict:
    return Code::Conflict;
  case R::Devices:
  case R::Options:
  case R::Slots:
  case R::Midi:
  case R::Pipes:
    return Code::Full;
  case R::Bus:
    return Code::Bandwidth;
  case R::Transport:
    return Code::Unsupported;
  case R::Memory:
    return Code::Memory;
  default:
    return Code::Invalid;
  }
}
// R79 handles descriptor parsing and transport bandwidth. Give each direction
// and cable its own role. One nonzero group represents a known return path.
inline Info describe(const inv::Hub &hub, uint32_t epoch, unsigned index, Key key, uint32_t group,
                     uint32_t rate, bool writable = false) {
  using K = inv::Kind;
  Info info{key, 0, Path::UsbHost, group, rate, result(hub.eligible(epoch, index))};
  const auto *node = hub.find(epoch);
  if (!node || index >= node->count)
    return info;
  auto &o = node->options[index];
  switch (o.kind) {
  case K::MidiIn:
    info.caps = Keys;
    break;
  case K::MidiOut:
    info.caps = MidiOut;
    break;
  case K::Panel:
    info.caps = Panel | MidiOut;
    break;
  case K::AudioIn:
    info.caps = Capture;
    break;
  case K::AudioOut:
    info.caps = Playback;
    break;
  case K::Storage:
    info.caps = Byte(Read | (writable ? Write : 0));
    break;
  }
  // Only bind native stereo PCM16 here. A converting driver can advertise
  // its post-conversion contract via Graph::attach instead.
  if (o.audio()) {
    info.rate = o.rate;
    if (info.blocked == Code::Ok &&
        (o.rate != rate || o.channels != 2 || o.width != 2 || o.bits != 16))
      info.blocked = Code::Format;
  }
  return info;
}
struct Binding {
  Ticket ticket{};
  uint32_t lease{};
  Byte cable{};
  Code open(Graph &g, inv::Hub &hub, uint32_t epoch, unsigned index, Key key, uint32_t group, IO io,
            bool writable = false) {
    if (ticket.generation)
      return Code::Conflict;
    auto info = describe(hub, epoch, index, key, group, g.patch().rate, writable);
    if (!info.caps)
      return info.blocked;
    cable = hub.find(epoch)->options[index].cable;
    if (info.blocked == Code::Ok)
      info.blocked = result(hub.open(epoch, index, lease));
    auto status = g.attach(info, io, ticket);
    // Backpressure on reset leaves a valid binding. Resume still needs its lease.
    if (lease && (!ticket.generation || g.view(key).state != Code::Ok)) {
      hub.close(lease);
      lease = 0;
    }
    return status;
  }
  Code complete(Graph &g, inv::Hub &hub, uint32_t id, Frame frame, const Byte (&data)[4]) const {
    if (!lease || id != lease || hub.page(id, 0).empty())
      return Code::Stale;
    return incoming(g, ticket, cable, frame, data);
  }
  // Driver stops submissions and cancels DMA before calling close.
  Code close(Graph &g, inv::Hub &hub, Frame f) {
    auto r = g.detach(ticket, f);
    if (r == Code::Busy || r == Code::Stale)
      return r;
    if (lease)
      hub.close(lease);
    *this = {};
    return r;
  }
};
} // namespace r158::usb
