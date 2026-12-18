#pragma once
#include "command.hpp"
#include "editor.hpp"
#include "grooves.hpp"
#include <cstring>
#include <initializer_list>

// The standalone conductor is a client of the public API just like a surface.
// It never rewrites the song on a timer. It cues the next section one bar ahead.
namespace train {
struct Session {
  mini::Sequencer seq;
  unsigned song = 1, arp = 0;
  bool automatic = false;
  unsigned barSeen = ~0u;
  mini::Id queued = 0;
  explicit Session(mini::Sink sink) : seq(sink) {}
  void manual() {
    if (queued) seq.cancel(queued);
    queued = 0;
    automatic = false;
  }
  void load(unsigned index, bool show = false) {
    manual();
    seq.panic();
    song = index;
    arp = 0;
    mini::demo::load(seq, song);
    if (!show) return;
    automatic = true;
    barSeen = ~0u;
    // Leave room for the first bass line. The four initially silent parts join on bar 3.
    for (int tr : {1, 3, 6, 7})
      seq.request({mini::Op::StopTrack, {tr, 0}});
    seq.play();
  }
  void conduct() {
    using namespace mini;
    if (!automatic) return;
    const auto t = seq.transport();
    auto n = unsigned(t.position / bar);
    if (n == barSeen || !t.playing) return;
    barSeen = n;
    queued = 0;
    const unsigned next = (n + 1) % 16;
    constexpr int changes[] = {0, -1, 0, -1, 1, -1, -1, 2, 0, -1, 1, -1, 0, -1, 1, 2};
    const int scene = changes[next];
    if (scene < 0) return;
    if (next == 0 || next == 8) {
      // A breakdown followed by the whole band. Use one token for cancellation.
      const Id id = 0xf0000000u | (n & 0x0fffffffu);
      for (int tr = 0; tr < tracks; ++tr) {
        bool rest = next == 0 ? (tr == 1 || tr == 3 || tr == 6 || tr == 7) : (tr < 4 || tr == 7);
        seq.request({rest ? Op::StopTrack : Op::Launch, {tr, 0}, When::NextBar, 0, {}, id});
      }
      queued = id;
    } else
      queued = seq.request({Op::Scene, {0, scene}, When::NextBar}).id;
  }
  void tick() {
    conduct();
    seq.advance(48);
  }
  void key(mini::Midi m, int monitor = 5) {
    seq.input(mini::Input::Record, m);
    if (arp && (m.on() || m.off()))
      seq.input(mini::Input::Arp, m, arp - 1);
    else
      seq.input(mini::Input::Monitor, m, monitor);
  }
  bool command(const char *line) {
    using namespace mini;
    unsigned args[3] = {}, &x = args[0], &y = args[1], &z = args[2];
    if (!std::strcmp(line, "start"))
      seq.play();
    else if (!std::strcmp(line, "show"))
      load(1, true);
    else if (!std::strcmp(line, "manual"))
      manual();
    else if (!std::strcmp(line, "panic")) {
      manual();
      seq.panic();
      arp = 0;
    } else if (mm::match(line, "song", args, 1) && x <= 5)
      load(x);
    else if (mm::match(line, "tempo", args, 1))
      return bool(seq.tempo(1000 * x));
    else if (mm::match(line, "key", args, 3) && x == 1 && y < 128 && z < 128)
      key(Midi::note(y, z, 5, 1));
    else if (mm::match(line, "scene", args, 1) && x < 3) {
      manual();
      return bool(
          seq.request({Op::Scene, {0, int(x)}, seq.transport().playing ? When::NextBar : When::Now}));
    } else if (mm::match(line, "mute", args, 2) && x >= 1 && x <= tracks && y <= 1) {
      auto mix = seq.mix(x - 1);
      mix.mute = y;
      return bool(seq.mix(x - 1, mix));
    } else if (mm::match(line, "mix", args, 3) && x >= 1 && x <= tracks && y <= 48 && z <= 50) {
      auto mix = seq.mix(x - 1);
      mix.transpose = int(y) - 24;
      mix.swing = z;
      return bool(seq.mix(x - 1, mix));
    } else if (mm::match(line, "take", args, 1) && x <= tracks) {
      if (x) {
        // A part can be resting during a breakdown. A rejected take leaves
        // the conductor's return cue intact.
        if (!seq.overdub(x - 1)) return false;
        manual();
      } else
        seq.endTake();
    } else if (mm::match(line, "undo", args, 1) && x >= 1 && x <= tracks)
      return bool(seq.undo({int(x) - 1, seq.head(x - 1).slot}));
    else if (mm::match(line, "capture", args, 1) && x >= 1 && x <= tracks) {
      if (!seq.capture({int(x) - 1, seq.head(x - 1).slot})) return false;
      manual();
    } else if (mm::match(line, "arp", args, 1) && x <= tracks) {
      const bool running = seq.transport().playing;
      manual();
      seq.stop();
      arp = x;
      if (running) seq.play();
    } else
      return false;
    return true;
  }
  void dispatch(const char *line, char *reply, unsigned cap) {
    if (!std::strncmp(line, "score ", 6)) {
      if (!std::strcmp(line, "score stop")) manual();
      score::handle(seq, line, reply, cap);
      if (cap && reply && !std::strcmp(reply, "OK") &&
          (!std::strncmp(line, "score launch ", 13) || !std::strncmp(line, "score chain ", 12)))
        manual();
      return;
    }
    score::detail::Reply out{reply, cap};
    out.result(command(line));
  }
  void status(char *reply, unsigned cap, unsigned audioPeak, unsigned tickPeak, unsigned late,
              unsigned usbDrops, unsigned over, unsigned under) {
    using namespace mini;
    auto t = seq.transport();
    unsigned mute = 0;
    for (int tr = 0; tr < tracks; tr++)
      mute |= unsigned(seq.mix(tr).mute) << tr;
    score::detail::Reply out{reply, cap};
    out.text("{\"seq\":[");
    out.number(song);
    out.next(t.playing);
    out.next(t.milliBpm / 1000);
    out.next(t.position / step);
    out.next(t.recorder + 1);
    out.next(seq.rows());
    out.next(mute);
    out.next(seq.head(0).slot);
    out.next(arp);
    out.next(0);
    out.next(0);
    out.next(seq.stats().emitted);
    out.next(seq.stats().overflow);
    out.next(over);
    out.next(0);
    out.text("],\"engine\":[1,1,");
    out.number(seq.stats().emitted);
    out.next(over);
    out.text("],\"routes\":[9,9,12,12,12,12,9,9,9,9],\"show\":[");
    out.number(automatic);
    out.next(audioPeak);
    out.next(tickPeak);
    out.next(late);
    out.next(usbDrops);
    out.next(under);
    out.text("]}");
    if (out.full) out.result(false);
  }
};
} // namespace train
