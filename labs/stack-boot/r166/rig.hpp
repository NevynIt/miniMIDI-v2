#pragma once
#include "player.hpp"
#include "rp.hpp"
#include <cstdio>

namespace r163 {
bool sendHost(Ports &, Key, const Event &);
}
namespace crossing {
using namespace r158;
using namespace r163;
using Engine = mm164::Player;
constexpr unsigned profile = R163_BOARD;
static_assert(profile >= 1 && profile <= 3);
constexpr unsigned pages = profile == 1 ? 70 : 10;
constexpr Key source = 200, usbOut = 201, drive = 202, din = 203, midiOut = 204,
              pc = 205, monitor = 206;
struct Takes {
  Byte data[2][pages][2048]{};
  uint32_t ids[2]{};
  mm160::Store store() {
    return {this, 100,
            [](void *ctx, uint32_t id, uint32_t k, Byte *bytes) {
              auto &s = *static_cast<Takes *>(ctx);
              if (k >= pages || !id || s.ids[id % 2] != id)
                return false;
              memcpy(bytes, s.data[id % 2][k], 2048);
              return true;
            },
            [](void *ctx, uint32_t id, uint32_t k, const Byte *bytes) {
              auto &s = *static_cast<Takes *>(ctx);
              if (k >= pages || !id)
                return false;
              if (!k)
                s.ids[id % 2] = id;
              if (s.ids[id % 2] != id)
                return false;
              memcpy(s.data[id % 2][k], bytes, 2048);
              return true;
            },
            [](void *, uint32_t) { return true; }};
  }
};
// Keep hardware leases outside graph.pb. Each arrival has a separate logical
// ticket. Only the player performs musical mapping and holds release state.
struct Rig {
  Engine &p;
  Graph wire{{this, nullptr, [](void *ctx, Key k, const Event &e) {
                auto &r = *static_cast<Rig *>(ctx);
                if (k == din || (k == 105 && r.plain))
                  k = mm164::Keys;
                if (k < 101 || k > 106)
                  return false;
                r.last = r.p.receive(r.roles[k - 101], e.status, e.a, e.b);
                if (r.last != Code::Ok)
                  ++r.refused;
                return true;
              }}};
  Ports io{wire, {mm164::BKeys, mm164::BPanel, monitor, pc, din, 207, true}};
  Ticket roles[6]{};
  Code last = Code::Ok;
  unsigned refused{}, late{}, peak{}, drops{}, paints{};
  int16_t block[96]{};
  Graph::Audio scratch;
  apc::Feedback old[2]{};
  bool painted[2]{};
  bool dinActive{}, plain{};
  Ticket tx{};
  explicit Rig(Engine &player) : p(player) {
    io.devices.context = this;
    io.devices.notify = [](void *ctx, Key k, Frame, Change c) {
      static_cast<Rig *>(ctx)->change(k, c);
    };
  }
  void change(Key k, Change c) {
    if (c == Change::Input)
      return;
    if (k == pc && c == Change::Detach)
      restorePC = false;
    if (k == midiOut) {
      if (c == Change::Attach) {
        IO sink{};
        sink.user = this;
        sink.send = [](void *ctx, const Event &e) {
          return sendHost(static_cast<Rig *>(ctx)->io, midiOut, e);
        };
        if (p.graph.attach({k, MidiOut, Path::UsbHost}, sink, tx) != Code::Ok)
          ++refused;
      } else if (tx.generation) {
        if (p.graph.detach(tx, p.frame()) != Code::Ok)
          ++refused;
        tx = {};
      }
      return;
    }
    if (k < 101 || k > 106)
      return;
    auto physical = k;
    if (k == 105 && plain)
      k = 101;
    auto &t = roles[k - 101];
    if (k == 103 || k == 106)
      painted[k == 106] = false;
    if (c == Change::Attach) {
      auto rc = p.attach(k, t, wire.view(physical).info.path);
      if (rc != Code::Ok)
        ++refused;
    } else if (t.generation) {
      if (p.detach(t) != Code::Ok)
        ++refused;
      t = {};
    }
  }
  Code pcKeys(bool on) {
    if (plain == on)
      return Code::Ok;
    if (on && (roles[0].generation || reservedKeys()))
      return Code::Conflict;
    bool live = wire.view(105).state == Code::Ok;
    if (live)
      change(105, Change::Detach);
    plain = on;
    if (live)
      change(105, Change::Attach);
    return Code::Ok;
  }
  bool reservedKeys() const {
    for (auto &r : io.routes)
      if (r.choice.key == 101)
        return true;
    return false;
  }
  Code serial(bool on) {
    if (on) {
      if (roles[0].generation || plain || reservedKeys())
        return Code::Conflict;
      auto rc = io.enable(Din);
      if (rc != Code::Ok)
        return rc;
      rc = p.attach(101, roles[0], Path::Din);
      if (rc == Code::Ok)
        dinActive = true;
      else
        io.disable(Din);
      return rc;
    }
    if (!dinActive)
      return Code::Absent;
    auto rc = io.disable(Din);
    if (rc == Code::Ok) {
      change(101, Change::Detach);
      dinActive = false;
    }
    return rc;
  }
  bool start() { return prepare() && io.start(); }
  bool prepare() {
    Ticket src;
    IO capture{};
    capture.user = this;
    capture.pull = [](void *ctx, Frame, unsigned n, int16_t *d) {
      memcpy(d, static_cast<Rig *>(ctx)->block, 4 * n);
      return true;
    };
    if (wire.attach({source, Capture, Path::Virtual}, capture, src) != Code::Ok)
      return false;
    auto cfg = wire.patch();
    for (auto sink : {pc, usbOut})
      if (!cfg.stereo(cfg.find(source), cfg.add(sink, Playback)))
        return false;
    return wire.apply(cfg) == Code::Ok;
  }
  Code bind(Key key, uint32_t epoch, unsigned index) {
    if (index >= inv::maxOptions)
      return Code::Invalid;
    auto c = io.devices.save(key, {epoch, Byte(index)}, true);
    if (!c.key)
      return Code::Stale;
    bool match = (key == 101 || key == 102 || key == 104)
                     ? c.kind == Kind::MidiIn
                 : key == 103    ? c.kind == Kind::Panel
                 : key == usbOut ? c.kind == Kind::AudioOut
                 : key == drive  ? c.kind == Kind::Storage
                                 : key == midiOut && c.kind == Kind::MidiOut;
    if (!match)
      return Code::Unsupported;
    if (key == 101 && (dinActive || plain))
      return Code::Conflict;
    for (auto &r : io.routes)
      if (r.choice.key && r.choice.path == c.path &&
          ((key == midiOut && r.choice.key <= 104) ||
           (key <= 104 && r.choice.key == midiOut)))
        return Code::Cycle;
    if (key == 102 || key == 103) {
      for (auto &r : io.routes)
        if (r.choice.key == (205 - key) && r.choice.path != c.path)
          return Code::Conflict;
    }
    return io.assign(c);
  }
  void poll() { io.poll(p.frame()); }
  bool render(unsigned n) {
    if (!n || n > 48)
      return false;
    Frame f = p.frame();
    bool ok = p.render(block, n);
    if (p.frame() != f + n) {
      io.mute();
      return false;
    }
    for (unsigned i = 0; i < 2 * n; i++)
      peak = std::max(peak, unsigned(std::abs(int(block[i]))));
    if (wire.render(f, n, scratch) != Code::Ok)
      ++drops;
    io.now = p.frame();
    return ok;
  }
  bool paint(unsigned view) {
    if (view > 1)
      return false;
    Key k = view ? 106 : 103;
    auto t = wire.view(k).ticket;
    apc::Feedback image;
    if (!t.generation || !p.feedback(view, image))
      return false;
    for (unsigned i = 0; i < 55; i++) {
      auto &v = image.lamps[i];
      if (painted[view] && v == old[view].lamps[i])
        continue;
      if (wire.feedback(t, {p.frame(), v[1], v[2], v[3]}) != Code::Ok)
        return false;
      old[view].lamps[i] = v;
      ++paints;
    }
    painted[view] = true;
    return true;
  }
  void mute() {
    restorePC = false;
    if(io.running) io.mute();
    p.enabled = false;
  }
  bool restorePC{};
  void panic() {
    restorePC = io.sendPCM;
    if(io.running) io.mute();
    p.panic();
    wire.panic(p.frame());
  }
  bool resume() {
    if (wire.resume(p.frame()) != Code::Ok || !p.resume())
      return false;
    io.sendPCM = restorePC && io.outputAlt && p.enabled;
    restorePC = false;
    return true;
  }
};
} // namespace crossing
