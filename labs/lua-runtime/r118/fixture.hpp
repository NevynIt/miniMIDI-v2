// Local test bed. These capabilities are never encoded as musical commands.
#pragma once
#include "console.hpp"
namespace demo {
using namespace r118;
struct Band {
  live::Music music;
  r117::Boots boots{{301, 402, 517, 616}};
  r117::Rack rack{boots};
  r117::Fit costs{};
  Console console{music, rack};
  Line line;
  Command cmd;
  Reply reply;
  u32 block = 0, session = 700, hash = 2166136261u, attacks = 0, releases = 0, first = 0;
  u8 key = 0, grant = 15;
  int16_t pcm[96]{};
  static void tap(void *ctx, const mini::Output &o) {
    auto &b = *static_cast<Band *>(ctx);
    if (o.port == mini::Port::Playback && o.track == 2) {
      if (o.midi.on()) {
        ++b.attacks;
        b.first = o.frame;
        b.key = o.midi.a;
      }
      if (o.midi.off()) ++b.releases;
    }
    live::Music::sequenced(&b.music, o);
  }
  Band() {
    for (auto &c : costs.board)
      c = {4096, 65536, 200, 750, 1, 2};
    music.init();
    music.song.tempo = 120;
    auto &steps = music.song.clip[2][0].steps;
    for (auto &s : steps)
      s = {};
    constexpr u8 keys[] = {62, 65, 69, 72};
    for (int i = 0; i < 4; i++)
      steps[8 * i] = {keys[i], 96};
    music.rebuild();
    music.seq.attach({this, tap});
    music.seq.play();
    connect(true);
    console.begin(0);
  }
  void connect(bool on) {
    line.clear();
    console.session(on ? ++session : 0);
  }
  void panic() {
    music.panic = true;
    music.seq.panic();
    music.quiet();
    rack.panic();
    console.begin(block);
  }
  void tick() {
    const auto &s = rack.read();
    if (s.pending() && s.request == console.cue().id)
      for (u8 bit = 1; bit <= 8; bit *= 2)
        if ((s.missing() & bit) && (grant & bit))
          rack.ack(bit, r117::respond(console.cue(), bit, boots.id[r117::index(bit)], Code::ok), block);
    music.render(pcm, 48);
    for (auto v : pcm)
      hash = (hash ^ u16(v)) * 16777619u;
    ++block;
    rack.begin(block, boots);
    console.begin(block);
  }
  const char *input(const char *text) {
    reply.line[0] = 0;
    while (*text) {
      auto event = line.feed(*text++, cmd);
      if (event == Line::musical)
        console.handle(cmd, reply, &costs);
      else if (event == Line::invalid)
        return "invalid\n";
      else if (event == Line::legacy)
        return "native\n";
    }
    return reply.line;
  }
};
} // namespace demo
