#pragma once
#include "rig.hpp"
namespace crossing {
struct Console {
  Rig &rig;
  Engine &p;
  Ports &io;
  char reply[256]{};
  explicit Console(Rig &r) : rig(r), p(r.p), io(r.io) {}
  const char *status() {
    auto pos = mm160::position(p.song, 2);
    auto usage = p.rack.demand();
    snprintf(reply, sizeof reply,
             "%s MMP%lu frame=%llu enabled=%d pc=%d held=%u slots=%04x "
             "programs=%u/3 voices=%u/6 step=%u first=%u tape=%lu max=%ums "
             "peak=%u late=%u errors=%lu/%u/%u %s",
             board[profile].name, (unsigned long)p.project.version(),
             (unsigned long long)p.frame(), p.enabled, io.sendPCM,
             p.graph.held(), p.graph.patch().enabled, usage.pages, usage.voices,
             pos.step + 1, pos.window(4, 0) + 1, (unsigned long)p.tape.take(),
             pages * 10, rig.peak, rig.late, (unsigned long)io.errors,
             rig.refused, rig.drops, p.error ? p.error : "ready");
    return reply;
  }
  const char *command(const char *s) {
    unsigned a, b, c, d;
    constexpr auto ok = "ready";
    if (!strcmp(s, "state"))
      return status();
    if (!strcmp(s, "ping"))
      return board[profile].name;
    if (!strcmp(s, "error clear")) {
      p.clearError();
      return ok;
    }
    if (!strcmp(s, "bootsel") || !strcmp(s, "BOOTSEL") ||
        !strcmp(s, "reboot")) {
      rig.panic();
      io.reboot(s[0] != 'r');
    }
    if (!strcmp(s, "panic")) {
      rig.panic();
      return ok;
    }
    if (!strcmp(s, "resume"))
      return rig.resume() ? ok : "paused";
    if (!strcmp(s, "mute")) {
      rig.mute();
      return ok;
    }
    if (!strcmp(s, "enable")) {
      if (p.graph.muted())
        return "resume first";
      p.enabled = true;
      io.sendPCM = io.outputAlt;
      return io.sendPCM ? "ready" : "local only";
    }
    if (!strcmp(s, "play")) {
      if (p.graph.muted())
        return "paused";
      p.song.play();
      return ok;
    }
    if (!strcmp(s, "stop")) {
      p.song.stop();
      p.tape.stop();
      return ok;
    }
    if (!strcmp(s, "loop"))
      return mm160::reason(p.tape.play());
    if (!strcmp(s, "undo"))
      return mm160::reason(p.tape.undo());
    if (!strcmp(s, "dub")) {
      if (p.tape.frames() > pages * 480)
        return "take exceeds RAM";
      if (p.tape.pending() || !p.tape.take())
        return "no committed loop";
      if (p.tape.previous())
        return "undo or export first";
      p.tape.stop();
      auto rc = p.tape.play();
      return mm160::reason(
          rc == mm160::Status::ok ? p.tape.overdub(p.tape.take() + 1) : rc);
    }
    if (sscanf(s, "print %u", &a) == 1) {
      if (!a || a > pages)
        return "take exceeds RAM";
      return mm160::reason(p.tape.record(1, 480 * a));
    }
    if (sscanf(s, "record %u", &a) == 1 && a < 8)
      return p.song.overdub(a) ? ok : "busy";
    if (!strcmp(s, "end")) {
      p.song.endTake();
      return ok;
    }
    if (sscanf(s, "seek %u", &a) == 1 && a >= 1 && a <= 32)
      return p.song.seek((a - 1) * mini::step) ? ok : "seek failed";
    if (sscanf(s, "note %u %u %u", &a, &b, &c) == 3 && a && a <= 16 &&
        b < 128 && c < 128)
      return p.play(a, c ? 144 : 128, b, c) ? ok : "note refused";
    if (sscanf(s, "midi %u %u %u %u", &a, &b, &c, &d) == 4 && a >= 101 &&
        a <= 106 && b >= 128 && b <= 255 && c < 128 && d < 128)
      return reason(p.receive(rig.roles[a - 101], b, c, d));
    if (sscanf(s, "on %u", &a) == 1 && bit(a))
      return mm159::reason(p.activate(a));
    if (sscanf(s, "off %u", &a) == 1 && bit(a))
      return mm159::reason(p.disable(a));
    if (sscanf(s, "patch %u %u %u", &a, &b, &c) == 3 && bit(a) && b < 7 &&
        c < 2)
      return mm159::reason(p.program(a, mm159::Sound(b), c));
    if (sscanf(s, "voices %u %u %u", &a, &b, &c) == 3 && bit(a) && b <= c &&
        c <= 6)
      return mm159::reason(p.configure(a, b, c));
    if (sscanf(s, "samples %u", &a) == 1 && a <= 3)
      return p.streams(a) ? ok : "media unavailable";
    if (!strcmp(s, "host"))
      return reason(io.enable(Host));
    if (!strcmp(s, "sd"))
      return reason(io.enable(Card));
    if (!strcmp(s, "sd off"))
      return reason(io.disable(Card));
    if (!strcmp(s, "din"))
      return reason(rig.serial(true));
    if (!strcmp(s, "din off"))
      return reason(rig.serial(false));
    if (!strcmp(s, "keys"))
      return reason(rig.pcKeys(true));
    if (!strcmp(s, "apc"))
      return reason(rig.pcKeys(false));
    if (sscanf(s, "port %u %u", &a, &b) == 2 && a < inv::maxDevices) {
      auto &n = io.devices.hub.nodes[a];
      if (!n.epoch || b >= n.count)
        return "absent";
      auto &o = n.options[b];
      snprintf(reply, sizeof reply,
               "path=%lu vid=%04x pid=%04x epoch=%lu options=%u kind=%u "
               "cable=%u itf=%u",
               (unsigned long)n.path, n.vid, n.pid, (unsigned long)n.epoch,
               n.count, unsigned(o.kind), o.cable, o.itf);
      return reply;
    }
    if (sscanf(s, "bind %u %u %u", &a, &b, &c) == 3)
      return reason(rig.bind(a, b, c));
    if (sscanf(s, "where %u", &a) == 1 && a) {
      for (auto &r : io.routes)
        if (r.choice.key == a)
          return reason(r.status);
      return reason(rig.wire.view(a).state);
    }
    if (sscanf(s, "lights %u", &a) == 1 && a < 2) {
      apc::Feedback image;
      if (!p.feedback(a, image))
        return "absent";
      static constexpr char hex[] = "0123456789abcdef";
      unsigned n = 0;
      for (auto v : image.keys) {
        reply[n++] = hex[v >> 4];
        reply[n++] = hex[v & 15];
      }
      reply[n] = 0;
      return reply;
    }
    if (sscanf(s, "forget %u", &a) == 1) {
      auto rc = io.forget(a);
      if (a == 102 || a == 103) {
        auto partner = io.forget(205 - a);
        if (rc == Code::Absent)
          rc = partner;
        if (partner != Code::Absent && partner != Code::Ok)
          return reason(partner);
      }
      return reason(rc);
    }
    if (sscanf(s, "read %u %u", &a, &b) == 2)
      return reason(io.prefetch(a, b));
    if (sscanf(s, "arm %u", &a) == 1)
      return p.enabled ? reason(io.arm(usbOut, a)) : "enable first";
    if (sscanf(s, "map %u %u", &a, &b) == 2 && a <= 16 && b <= 65535) {
      auto g = p.graph.patch();
      if (g.find(mm164::Keys) == none)
        return "no keys";
      auto &m = g.port[g.find(mm164::Keys)].in;
      if (a)
        m.cables[a - 1] = b;
      else
        m.system = b;
      return reason(p.graph.apply(g));
    }
    if (sscanf(s, "out %u %u", &a, &b) == 2 && a <= 16 && b <= 65535) {
      auto g = p.graph.patch();
      auto i = g.find(midiOut);
      if (i == none)
        return "bind MIDI output";
      if (a)
        g.port[i].out.channels[a - 1] = b;
      else
        g.port[i].out.system = b;
      return reason(p.graph.apply(g));
    }
    if (sscanf(s, "thru %u %u", &a, &b) == 2 && a < 2 && b < 2) {
      auto g = p.graph.patch();
      auto i = g.find(midiOut);
      if (i == none)
        return "bind MIDI output";
      if (g.find(mm164::Keys) == none)
        return "no keys";
      auto &k = g.port[g.find(mm164::Keys)];
      k.thru = a ? at(i) : 0;
      k.thruSystem = b ? at(i) : 0;
      return reason(p.graph.apply(g));
    }
    return "invalid";
  }
};
} // namespace crossing
