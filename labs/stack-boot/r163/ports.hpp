#pragma once
#include "usb.hpp"

namespace r163 {
using namespace r158;
namespace inv = bridge::inventory;
using Kind = inv::Kind;

enum Board { PiZero, WeAct, Zero, YD };
struct BoardInfo {
  const char *name;
  unsigned ramKiB, appMiB, mhz, dp, tx, sda, sck;
};
inline constexpr BoardInfo board[] = {
    {"RP2040-PiZero", 264, 16, 120, 6, 0, 4, 18},
    {"WeAct-RP2350B", 520, 16, 144, 16, 32, 2, 10},
    {"RP2040-Zero", 264, 2, 120, 6, 0, 2, 10},
    {"YD-RP2040", 264, 2, 120, 16, 0, 2, 10}};

enum Service : unsigned {
  Host,
  Din,
  Control,
  Card,
  Hat,
  LinkBus,
  Codec,
  Aux,
  Count
};
struct Claim {
  uint64_t pins{};
  unsigned dma{}, pio{}, units{};
};
constexpr uint64_t pins(unsigned first, unsigned width = 2) {
  return ((uint64_t(1) << width) - 1) << first;
}
// PIO masks reserve the program bank as well as state machines.
// No component may change GPIO before admission. Only one foreground owner.
struct Plan {
  Board id;
  Claim used[Count]{};
  unsigned conflict = Count;
  uint64_t collision{};
  Claim request(Service s) const {
    auto b = board[id];
    switch (s) {
    case Host:
      return {pins(b.dp), 128, 1};
    case Din:
      return {pins(b.tx), 0, 0, 1};
    case Control:
      return {pins(b.sda), 0, 0, 2};
    case Card:
      return {pins(b.sck, 4), 0, 0, 4};
    case LinkBus:
      return id == PiZero ? Claim{pins(4) | pins(8, 8), 15, 3, 2} : Claim{};
    case Codec:
      return id == PiZero ? Claim{pins(12, 4), 12, 2} : Claim{};
    default:
      return {};
    }
  }
  Code reserve(Service s, Claim spec = {}) {
    if (s >= Count)
      return Code::Invalid;
    if (s != Hat && s != Aux)
      spec = request(s);
    if (!spec.pins)
      return Code::Unsupported;
    if (s == Hat && id == PiZero && (spec.pins & (pins(6) | pins(18, 4))))
      return Code::Unsupported;
    conflict = Count;
    collision = 0;
    for (unsigned i = 0; i < Count; i++) {
      auto &v = used[i];
      if ((i == s && v.pins) || (v.pins & spec.pins) || (v.pio & spec.pio) ||
          (v.dma & spec.dma) || (v.units & spec.units)) {
        conflict = i;
        collision = v.pins & spec.pins;
        return Code::Conflict;
      }
    }
    used[s] = spec;
    return Code::Ok;
  }
  void release(Service s) {
    if (s < Count)
      used[s] = {};
  }
};
struct Capacity {
  unsigned internal, external;
  Code admit(unsigned ram, unsigned psram) const {
    return ram <= internal && psram <= external ? Code::Ok : Code::Memory;
  }
};
constexpr Capacity capacity(Board b, unsigned proven = 0) {
  return {board[b].ramKiB * 1024, b == WeAct ? proven : 0};
}
struct Image {
  Board target;
  unsigned base, bytes;
  bool standalone;
};
constexpr bool fits(Board b, Image i) {
  return i.standalone && i.target == b && i.base == 0x10000000 && i.bytes &&
         i.bytes <= board[b].appMiB * 1024 * 1024;
}

// A saved identity names a socket and interface, never the temporary address.
// Path 0 asks for a unique model match. A path is an explicit user choice.
struct Choice {
  Key key{};
  uint32_t path{};
  uint16_t vid{}, pid{};
  Kind kind{};
  Byte itf{}, alt{}, cable{}, ep{};
  bool
      rawKeys{}; // R157 consumes keybed protocol through its own panel callback
};
struct Endpoint {
  uint32_t epoch{};
  Byte option{};
};
struct Session {
  Endpoint endpoint{};
  usb::Binding port{};
};
enum class Change { Attach, Input, Detach };
struct Discovery {
  // Runs outside the Graph lock. Drain one R157 action before another arrives.
  void *context{};
  void (*notify)(void *, Key, Frame, Change){};
  void report(Key k, Frame f, Change c) {
    if (notify)
      notify(context, k, f, c);
  }
  Graph &graph;
  inv::Hub hub{};
  Session open[ports]{};
  explicit Discovery(Graph &g) : graph(g) { hub.fullSpeedPlan = true; }
  Code attach(uint32_t path, Byte addr, uint16_t vid, uint16_t pid,
              bridge::Bytes descriptor, uint32_t &epoch) {
    return usb::result(hub.attach(path, addr, vid, pid, descriptor, 0, epoch));
  }
  Choice save(Key key, Endpoint e, bool raw = false) const {
    auto n = hub.find(e.epoch);
    if (!n || e.option >= n->count)
      return {};
    auto &o = n->options[e.option];
    return {key,   n->path, n->vid,  n->pid, o.kind,
            o.itf, o.alt,   o.cable, o.ep,   raw};
  }
  Code resolve(const Choice &c, Endpoint &e) const {
    e = {};
    if (!c.key)
      return Code::Invalid;
    for (auto &n : hub.nodes) {
      if (!n.epoch || (c.path && c.path != n.path) || n.vid != c.vid ||
          n.pid != c.pid)
        continue;
      for (Byte i = 0; i < n.count; i++) {
        auto &o = n.options[i];
        if (o.kind != c.kind || o.itf != c.itf || o.alt != c.alt ||
            o.cable != c.cable || o.ep != c.ep)
          continue;
        if (e.epoch) {
          e = {};
          return Code::Conflict;
        }
        e = {n.epoch, i};
      }
    }
    return e.epoch ? Code::Ok : Code::Absent;
  }
  Session *get(Key key) {
    for (auto &s : open)
      if (key && s.port.ticket.key == key)
        return &s;
    return nullptr;
  }
  // Only the R112 fixed-rate PCM output path bypasses the normal 64 B bulk
  // limit.
  static bool stereo(const inv::Node &n, const inv::Option &o) {
    return n.vid == 0x001f && n.pid == 0x0b21 && n.size == 218 &&
           o.kind == Kind::AudioOut && o.ep == 3 && o.itf == 1 && o.alt == 1 &&
           o.rate == 48000 && o.channels == 2 && o.bits == 16 && o.width == 2 &&
           o.packet == 384 && !o.feedback;
  }
  Code bind(const Choice &c, IO io) {
    Endpoint e;
    auto result = resolve(c, e);
    if (result != Code::Ok)
      return result;
    auto &n = *hub.find(e.epoch);
    auto &o = n.options[e.option];
    if (o.audio() && !stereo(n, o))
      return Code::Unsupported;
    if (!o.audio() && o.packet > 64)
      return Code::Format;
    if (get(c.key))
      return Code::Conflict;
    auto info = usb::describe(hub, e.epoch, e.option, c.key, n.path,
                              graph.patch().rate);
    if (info.blocked != Code::Ok)
      return info.blocked;
    if (c.rawKeys && o.kind == Kind::MidiIn)
      info.caps = Panel;
    for (auto &s : open)
      if (!s.port.ticket.generation) {
        auto &b = s.port;
        auto r = hub.open(e.epoch, e.option, b.lease);
        if (r != inv::Result::Ok)
          return usb::result(r);
        s.endpoint = e;
        b.cable = o.cable;
        result = graph.attach(info, io, b.ticket);
        if (!b.ticket.generation || graph.view(c.key).state != Code::Ok) {
          hub.close(b.lease);
          b.lease = 0;
          if (!b.ticket.generation)
            s = {};
        }
        return result;
      }
    return Code::Full;
  }
  Code close(Key key, Frame f) {
    auto s = get(key);
    if (!s)
      return Code::Stale;
    auto r = s->port.close(graph, hub, f);
    if (!s->port.ticket.generation) {
      *s = {};
      report(key, f, Change::Detach);
    }
    return r;
  }
  Code detach(uint32_t epoch, Frame f) {
    if (!hub.find(epoch))
      return Code::Stale;
    Code result = Code::Ok;
    for (auto &s : open)
      if (s.endpoint.epoch == epoch) {
        auto r = close(s.port.ticket.key, f);
        if (r == Code::Busy || r == Code::Stale)
          return r;
        if (r != Code::Ok)
          result = r;
      }
    hub.detach(epoch);
    return result;
  }
  Code receive(uint32_t lease, Frame frame, const Byte (&data)[4]) {
    for (auto &s : open)
      if (lease && lease == s.port.lease) {
        auto *n = hub.find(s.endpoint.epoch);
        if (!n)
          return Code::Stale;
        auto kind = n->options[s.endpoint.option].kind;
        if (kind != Kind::MidiIn && kind != Kind::Panel)
          return Code::Unsupported;
        auto result = s.port.complete(graph, hub, lease, frame, data);
        report(s.port.ticket.key, frame, Change::Input);
        return result;
      }
    return Code::Stale;
  }
};
// Foreground read-through cache. Graph callbacks never wait for the bus.
struct Sector {
  uint32_t epoch{}, lba{}, token{};
  bool valid{}, pending{};
  alignas(4) Byte bytes[512]{};
  void clear() {
    valid = pending = false;
    epoch = 0;
    ++token;
  }
  uint32_t begin(uint32_t e, uint32_t block) {
    if (!e || pending)
      return 0;
    if (!++token)
      ++token;
    epoch = e;
    lba = block;
    valid = false;
    pending = true;
    return token;
  }
  bool done(uint32_t id, bool ok) {
    if (!pending || id != token)
      return false;
    pending = false;
    return valid = ok;
  }
  bool read(uint32_t e, bool write, uint32_t offset, Byte *dest,
            unsigned size) const {
    if (!e || e != epoch || write || !valid || offset / 512 != lba ||
        size > 512 - offset % 512)
      return false;
    memcpy(dest, bytes + offset % 512, size);
    return true;
  }
};
} // namespace r163
