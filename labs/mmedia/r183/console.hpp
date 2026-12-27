#pragma once
#include "card.hpp"
#include "concert.hpp"
namespace pizero {
template <class Bus> struct Console {
  Rig &rig;
  Media &media;
  hat::Panel<Bus> &lcd;
  unsigned late{}, maxUs{};
  bool prepared{}, dubPending{};
  Concert concert{};
  void cancel() {
    if (concert.running) {
      concert.finish(rig.p);
      if (rig.io.connected && rig.nativeRole == KeysRole && !rig.tickets[0].generation)
        rig.change(Native, r163::Change::Attach);
    }
  }
  const char *fault = nullptr;
  char text[164]{};
  void tick() {
    auto &t = rig.p.tape;
    if (dubPending && !t.active())
      dubPending = false;
    if (dubPending && !t.cursor() && !t.pending()) {
      dubPending = false;
      auto rc = t.overdub(2);
      if (rc != mm160::Status::ok)
        fault = mm160::reason(rc);
    }
    if (concert.running) {
      if (!rig.p.enabled || !concert.tick(rig)) {
        fault = "concert interrupted";
        cancel();
        rig.quiet();
      }
      return;
    }
    if (!rig.render(48))
      ++rig.errors;
    if (rig.panicRequested || (rig.p.graph.muted() && rig.p.enabled))
      rig.quiet();
  }
  const char *run(const char *s) {
    auto &p = rig.p;
    auto &io = rig.io;
    auto &d = io.devices;
    auto &t = p.tape;
    auto &song = p.song;
    unsigned a, b, c, e;
    auto eq = [&](const char *name) { return !strcmp(s, name); };
    auto ok = [&](bool good) { return good ? "ok" : p.error ? p.error : "refused"; };
    auto result = [&](mm159::Status r) { return ok(r == mm159::Status::ok); };
    bool bus = io.plan.used[r163::LinkBus].pins;
    bool idle = !p.enabled && !song.transport().playing && !t.active() && !io.sendPCM &&
                !io.receivePCM && !bus;
    if(eq("mute") || eq("unmute")) {rig.muted=eq("mute"); return "ok";}
    if(eq("banks"))return ok(idle && mountBank(io));
    if(streaming && (eq("sd off") || eq("link base") || eq("link follower")))return "busy";
    if(sscanf(s,"gm %u %u",&a,&b)==2 && a>0 && a<=16 && b<136 && streaming && bank.live()){
      auto patch=mm159::instrument(0);
      memcpy(patch.voice.literal[0],"TGM",3);
      patch.voice.literal[0][3]=b;
      return result(p.activate(a,&patch));
    }
    if(!song.transport().playing && song.transport().recorder<0){
      if(!strncmp(s,"chain ",6)){
        int order[8]{};
        unsigned n=strlen(s+6);
        if(!n || n>8)return "invalid";
        for(unsigned i=0;i<n;i++){
          order[i]=s[6+i]-'A';
          if(unsigned(order[i])>=5)return "invalid";
        }
        song.stop();
        for(int i=0;i<8;i++)song.chain(i,order,n);
        return ok(p.heads());
      }
      if(sscanf(s,"length %u %u",&a,&b)==2 && a<5 && b && b<=32){
        for(int i=0;i<8;i++)if(song.pattern({i,int(a)}).freeFrames)return "free";
        for(int i=0;i<8;i++){
          auto pat=song.pattern({i,int(a)});
          pat.length=b*mini::step;
          if(!song.pattern({i,int(a)},pat))return "invalid";
        }
        return ok(p.heads());
      }
    }
    if (eq("id") || eq("ping")) {
      snprintf(text, sizeof text,
               "R183 active=%u boot=%u enabled=%u slots=%04x events=%u errors=%u late=%u max_us=%u "
               "gaps=%u %s",
               media.active, media.selected, p.enabled, p.graph.patch().enabled,
               unsigned(rig.events), unsigned(rig.errors + io.errors), late, maxUs, rig.peer.gaps,
               p.error ? p.error
               : fault ? fault
                       : "ok");
      return text;
    }
    if (eq("bootsel") || eq("BOOTSEL") || eq("reboot")) {
      lcd.stop(rig.keys, p.frame());
      rig.quiet();
      r163::stopLink(rig.peer, p.frame());
      io.reboot(!eq("reboot"));
    }
    if (eq("panic") || eq("off")) {
      cancel();
      rig.quiet();
      r163::stopLink(rig.peer, p.frame());
      return "quiet";
    }
    if (concert.running)
      return "concert active, panic to stop";
    if (eq("on") || eq("resume")) {
      p.clearError();
      return ok(rig.enable());
    }
    if (eq("concert")) {
      if (!prepared || !p.enabled || media.active || io.host || io.serial.generation ||
          rig.nativeRole != KeysRole || t.take() || song.transport().playing || p.graph.held() ||
          p.graph.patch().enabled != 1 || !p.good())
        return "use fresh factory, prepare tape, on";
      prepared = false;
      concert.begin(p);
      return "ok";
    }
    if (eq("play")) {
      song.play();
      return "ok";
    }
    if (eq("stop")) {
      song.endTake();
      song.stop();
      t.stop();
      dubPending = false;
      return "ok";
    }
    if (eq("clear")) {
      fault = nullptr;
      p.clearError();
      return "ok";
    }
    if (sscanf(s, "seek %u", &a) == 1 && a && a <= 32)
      return ok(bool(song.seek(mini::step * (a - 1))));
    if (sscanf(s, "record %u", &a) == 1 && a < 8)
      return ok(bool(song.overdub(a)));
    if (eq("end")) {
      song.endTake();
      return "ok";
    }
    if (sscanf(s, "note %u %u %u", &a, &b, &c) == 3 && a && a <= 16 && b < 128 && c < 128)
      return ok(p.play(a, c ? 144 : 128, b, c));
    if (sscanf(s, "load %u", &a) == 1 && a && a <= 16)
      return result(p.activate(a));
    if (sscanf(s, "unload %u", &a) == 1 && a && a <= 16)
      return result(p.disable(a));
    if (sscanf(s, "program %u %u %u", &a, &b, &c) == 3 && a && a <= 16 && b < 7 && c <= 1)
      return result(p.program(a, mm159::Sound(b), c));
    if (sscanf(s, "voices %u %u %u", &a, &b, &c) == 3 && a && a <= 16 && b <= c && c <= 6)
      return result(p.configure(a, b, c));
    if (sscanf(s, "streams %u", &a) == 1 && a < 4)
      return ok(p.streams(a));
    if (eq("prepare tape")) {
      prepared = idle && !t.take() && Media::erase(0, tapeSize);
      return ok(prepared);
    }
    if (eq("print")) {
      if (!prepared || !p.enabled)
        return "prepare tape while off, then on";
      prepared = false;
      return mm160::reason(t.record(1, 48000));
    }
    if (eq("dub")) {
      dubPending = t.active() && t.take() == 1 && !t.previous();
      return ok(dubPending);
    }
    if (eq("loop"))
      return mm160::reason(t.play());
    if (eq("undo"))
      return mm160::reason(t.undo());
    if (eq("save 1") || eq("save 2"))
      return ok(idle && media.save(p, s[5] - '0'));
    if (eq("bankboot 1") || eq("bankboot 2"))
      return ok(idle && streaming && bank.live() && media.choose(s[9] - '0',true));
    if (eq("boot 0") || eq("boot 1") || eq("boot 2"))
      return ok(idle && media.choose(s[5] - '0'));
    if (eq("import 1") || eq("import 2"))
      return ok(idle && importCard(media, s[7] - '0', io));
    if (sscanf(s, "get %u %u", &a, &b) == 2) {
      auto src = media.source(a);
      if (!src.live() || b >= src.size)
        return "end";
      unsigned k = std::min<unsigned>(48, src.size - b);
      for (unsigned i = 0; i < k; i++)
        snprintf(text + 2 * i, 3, "%02x", src.memory[b + i]);
      return text;
    }
    if (eq("sd"))
      return reason(io.enable(r163::Card));
    if (eq("sd off"))
      return reason(io.disable(r163::Card));
    if (eq("din"))
      return reason(io.enable(r163::Din));
    if (eq("din off"))
      return reason(io.disable(r163::Din));
    if (eq("hat isolated")) {
      if (rig.startHat(lcd))
        return "ok";
      return rig.wiredForLink || bus ? "conflict" : "expander unavailable";
    }
    if (eq("hat status")) {
      constexpr const char *names[] = {"headless", "ready", "conflict", "expander unavailable",
                                       "I/O failure"};
      return names[unsigned(lcd.state)];
    }
    if (eq("hat off")) {
      lcd.stop(rig.keys, p.frame());
      return "reserved until power off";
    }
    if (eq("link base") || eq("link follower")) {
      if (io.plan.used[r163::Hat].pins || io.host)
        return "conflict";
      rig.wiredForLink = true;
      return reason(r163::startLink(rig.peer, eq("link base")));
    }
    if (eq("link off")) {
      r163::stopLink(rig.peer, p.frame());
      return "ok";
    }
    if (eq("pc"))
      return ok(io.sendPCM = p.enabled && io.outputAlt);
    if (eq("monitor"))
      return ok(io.receivePCM = p.enabled && io.inputAlt);
    if (eq("host") && streaming) return "busy";
    if (eq("host"))
      return reason(io.enable(r163::Host));
    if (sscanf(s, "native %u", &a) == 1) {
      for (auto &route : io.routes)
        if (route.choice.key == a)
          return "forget host choice first";
      return ok(rig.select(a));
    }
    if (sscanf(s, "lights %u", &a) == 1 && a < 2) {
      apc::Feedback f;
      if (!p.feedback(a, f))
        return "absent";
      for (unsigned i = 0; i < 73; i++)
        snprintf(text + 2 * i, 3, "%02x", f.keys[i]);
      return text;
    }
    if (sscanf(s, "map %u %u", &a, &b) == 2 && a <= 16 && b < 65536) {
      if (rig.keys.screen(rig.screen()).held)
        return "release first";
      auto cfg = p.graph.patch();
      auto ix = cfg.find(KeysRole);
      if (ix == none)
        return "absent";
      auto &in = cfg.port[ix].in;
      if (a)
        in.cables[a - 1] = b;
      else
        in.system = b;
      return reason(p.graph.apply(cfg));
    }
    if (sscanf(s, "port %u %u", &a, &b) == 2 && a < r163::inv::maxDevices) {
      auto &n = d.hub.nodes[a];
      if (!n.epoch || b >= n.count)
        return "absent";
      auto &o = n.options[b];
      snprintf(text, sizeof text,
               "path=%u vid=%04x pid=%04x epoch=%u options=%u kind=%u cable=%u itf=%u",
               unsigned(n.path), n.vid, n.pid, unsigned(n.epoch), n.count, unsigned(o.kind),
               o.cable, o.itf);
      return text;
    }
    if (sscanf(s, "bind %u %u %u", &a, &b, &c) == 3 && c < r163::inv::maxOptions) {
      auto choice = d.save(a, {b, Byte(c)}, true);
      using K = r163::Kind;
      if (!choice.key || a == rig.nativeRole ||
          !(((a == 101 || a == 104 || a == 105) && choice.kind == K::MidiIn) ||
            (a == 106 && choice.kind == K::Panel) || (a == Speaker && choice.kind == K::AudioOut) ||
            (a == Drive && choice.kind == K::Storage)))
        return "incompatible";
      return reason(io.assign(choice));
    }
    if (sscanf(s, "forget %u", &a) == 1)
      return reason(io.forget(a));
    if (sscanf(s, "state %u", &a) == 1)
      return reason(rig.wire.view(a).state);
    if (sscanf(s, "arm %u", &a) == 1 && p.enabled)
      return reason(io.arm(Speaker, a));
    if (sscanf(s, "route %u %u %u", &a, &b, &c) == 3 && c < 2)
      return reason(rig.route(a, b, c));
    if (sscanf(s, "midi %u %u %u %u", &a, &b, &c, &e) == 4 && a >= 101 && a <= 106 && b >= 128 &&
        b <= 255 && c < 128 && e < 128) {
      auto &tk = rig.tickets[a - 101];
      if (!tk.generation)
        return "absent";
      return reason(p.receive(tk, b, c, e));
    }
    return "unknown";
  }
};
} // namespace pizero
