#pragma once
#include "player.hpp"
#include "rp.hpp"
#include "peer.hpp"
#if R163_BOARD != 0
namespace r163 { inline Code startLink(Peer&,bool){return Code::Unsupported;} inline void stopLink(Peer&,Frame){} inline void pollLink(Peer&,Frame){} }
#endif
#include "clock.hpp"
#include "panel.hpp"
#include <cstdio>

namespace pizero {
using namespace r158;
using mm164::Player;
constexpr Key Out = 201, In = 202, Din = 203, SD = 204, Speaker = 205, Drive = 206;
constexpr Key Native = 207, NativePanel = 208;
constexpr Key KeysRole = mm164::Keys;

// The USB graph owns physical leases. The player owns the portable patch,
// including all channel maps. Never persist a device ticket in the project.
struct Rig {
  Player &p;
  Ticket tickets[6]{};
  Key nativeRole = KeysRole;
  uint32_t errors{}, events{};
  bool muted{};
  bool wiredForLink{};
  int16_t block[96]{};
  Graph::Audio audio;
  Graph wire{{this, music, panel}};
  r163::Ports io{wire, {Native, NativePanel, In, Out, Din, SD, true}};
  r163::Peer peer{wire, io.plan};
  hat::Surface keys{48000, action, this};
  Byte lamps[2][55]{};
  unsigned next[2]{};
  bool panicRequested{};
  explicit Rig(Player &player) : p(player) {}
  Key role(Key k) const { return k == Native ? nativeRole : k == NativePanel ? mm164::APanel : k; }
  static bool music(void *ctx, Byte slot, const Event &e) {
    auto &r = *static_cast<Rig *>(ctx);
    return e.status >= 240 || r.p.play(slot, e.status, e.a, e.b);
  }
  static bool panel(void *ctx, Key k, const Event &e) {
    auto &r = *static_cast<Rig *>(ctx);
    Key id = r.role(k);
    if (id < KeysRole || id > mm164::BPanel)
      return false;
    ++r.events;
    auto rc = r.p.receive(r.tickets[id - KeysRole], e.status, e.a, e.b);
    if (rc != Code::Ok)
      ++r.errors;
    // A player's resource refusal must not reset unrelated physical ports.
    return true;
  }
  void change(Key k, r163::Change c) {
    auto id = role(k);
    if (id < KeysRole || id > mm164::BPanel || c == r163::Change::Input)
      return;
    auto &t = tickets[id - KeysRole];
    if (c == r163::Change::Detach) {
      if (t.generation && p.detach(t) != Code::Ok)
        ++errors;
      t = {};
    } else {
      if (p.attach(id, t, k == Native || k == NativePanel ? Path::UsbDevice : Path::UsbHost) !=
          Code::Ok)
        ++errors;
      if (id == mm164::APanel || id == mm164::BPanel)
        memset(lamps[id == mm164::BPanel], 255, 55);
    }
  }
  bool select(Key id) {
    if (id != KeysRole && id != mm164::AKeys && id != mm164::Piano)
      return false;
    if (id == nativeRole)
      return true;
    if (io.connected)
      change(Native, r163::Change::Detach);
    nativeRole = id;
    if (io.connected)
      change(Native, r163::Change::Attach);
    return !io.connected || tickets[id - KeysRole].generation;
  }
  bool start() {
    Ticket src{};
    IO source{};
    source.user = this;
    source.pull = [](void *ctx, Frame, unsigned n, short *d) {
      memcpy(d, static_cast<Rig *>(ctx)->block, 4 * n);
      return true;
    };
    io.devices.context = this;
    io.devices.notify = [](void *v, Key k, Frame, r163::Change c) {
      static_cast<Rig *>(v)->change(k, c);
    };
    if (wire.attach({1, Capture, Path::Virtual}, source, src) != Code::Ok)
      return false;
    Project cfg = wire.patch();
    cfg.enabled = 65535;
    for (Key k : {Out, r163::Peer::base, r163::Peer::base + 2, Speaker})
      if (!cfg.stereo(cfg.find(1), cfg.add(k, Playback)))
        return false;
    return wire.apply(cfg) == Code::Ok && io.start();
  }
  Code route(Key from, Key to, bool add) {
    auto cfg = wire.patch();
    auto a = cfg.find(from), b = cfg.find(to);
    if (a == none || b == none)
      return Code::Absent;
    unsigned w = 0;
    for (unsigned i = 0; i < cfg.routes; i++) {
      auto link = cfg.audio[i];
      if (link.from != a || link.to != b)
        cfg.audio[w++] = link;
    }
    cfg.routes = w;
    if (add && !cfg.stereo(a, b))
      return Code::Full;
    return wire.apply(cfg);
  }
  void paint(unsigned view) {
    Key k = view ? Key(mm164::BPanel) : NativePanel;
    auto link = wire.view(k);
    apc::Feedback image;
    if (link.state != Code::Ok || !p.feedback(view, image))
      return;
    for (unsigned i = 0, sent = 0; i < 55 && sent < 8; i++) {
      auto j = next[view]++ % 55;
      auto packet = image.lamps[j];
      if (lamps[view][j] == packet[3])
        continue;
      if (wire.feedback(link.ticket, {p.frame(), packet[1], packet[2], packet[3]}) != Code::Ok)
        break;
      lamps[view][j] = packet[3];
      ++sent;
    }
  }
  bool render(unsigned n) {
    if (!n || n > 48)
      return false;
    auto at = p.frame();
    bool ok = p.render(block, n);
    if(muted) memset(block,0,n*4);
    if (p.frame() != at + n) {
      memset(block, 0, sizeof block);
      panicRequested = true;
      return false;
    }
    if (!p.enabled || p.graph.muted())
      memset(block, 0, 4 * n);
    if (wire.render(at, n, audio) != Code::Ok)
      ++errors;
    return ok;
  }
  void quiet() {
    io.mute();
    p.enabled = false;
    p.panic();
    wire.panic(p.frame());
    panicRequested = false;
  }
  bool enable() {
    if (wire.muted() && wire.resume(p.frame()) != Code::Ok)
      return false;
    if (p.graph.muted() && !p.resume())
      return false;
    return p.enabled = true;
  }
  Code claimHat() {
    if(R163_BOARD) return Code::Unsupported;
    if (wiredForLink)
      return Code::Conflict;
    auto &plan = io.plan;
    if (plan.used[r163::Hat].pins)
      return Code::Ok;
    return plan.reserve(r163::Hat, {r163::pins(4) | r163::pins(8, 8), 0, 0, 2});
  }
  template <class Bus> bool startHat(hat::Panel<Bus> &h) {
    if (claimHat() != Code::Ok)
      return false;
    return h.start(hat::Mode::RpExpander) == hat::Result::Ready;
  }
  hat::State screen() const {
    hat::State s;
    s.sound = p.enabled;
    s.panic = p.graph.muted();
    s.bpm = p.set.song.tempo;
    auto &cfg = p.graph.patch();
    auto i = cfg.find(KeysRole);
    if (i != none)
      for (unsigned c = 0; c < 16; c++)
        s.routes[c] = cfg.port[i].in.cables[c];
    s.enabled = cfg.enabled;
    if (hat::follow(s, p.song, 2))
      s.hits = hat::hits(s, p.song);
    if (p.error)
      snprintf(s.message, sizeof s.message, "%.18s", p.error);
    return s;
  }
  bool edit(hat::Action a) {
    if (a.a != 2 || a.b >= 5 || a.c >= 32)
      return false;
    auto &step = p.set.song.clip[a.a][a.b].steps[a.c];
    auto when = a.c * mini::step, gate = mini::step * 3 / 4;
    if (step.vel) {
      for (int i = 0; i < p.song.rows(); i++) {
        mini::Row row;
        if (p.song.row(i, row) && !row.pass && row.target.track == a.a && row.target.slot == a.b &&
            row.event.at == when && row.event.gate == gate && row.event.midi.a == step.key &&
            row.event.midi.b == step.vel) {
          p.song.erase(row.id);
          step.vel = 0;
          return true;
        }
      }
      return false;
    }
    auto before = p.song.rows();
    p.song.add({a.a, a.b}, {when, gate, mini::Midi::note(60, 96)});
    if (p.song.rows() != before + 1)
      return false;
    step.key = 60;
    step.vel = 96;
    return true;
  }
  static bool action(void *ctx, hat::Action a) {
    auto &r = *static_cast<Rig *>(ctx);
    auto &p = r.p;
    switch (a.kind) {
    case hat::Sound:
      if (a.a)
        return r.enable();
      r.quiet();
      return true;
    case hat::Transport:
      if (a.a)
        p.song.play();
      else
        p.song.stop();
      return true;
    case hat::Panic:
      r.quiet();
      return true;
    case hat::EditBegin:
      return r.edit(a);
    case hat::EditEnd:
      return true;
    case hat::Midi: {
      auto mask = r.screen().routes[a.a & 15];
      bool ok = true;
      for (Byte s = 1; s <= 16; s++)
        if (mask & bit(s))
          ok = p.play(s, a.a & 240, a.b, a.c) && ok;
      if (!ok)
        r.quiet();
      return ok;
    }
    }
    return false;
  }
};
} // namespace pizero
