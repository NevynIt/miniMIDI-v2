#pragma once
#include "../performance/music.hpp"
#include "apc.hpp"

// Worked host for the lab and regression. R164 can replace this whole file.
// Two independent keyboard inputs and two pad inputs, no sender tracking
// inside a merged cable. The stock Live sequencer is the only music clock.
struct Band {
  live::Music music;
  apc::Performance project;
  struct Inlet {
    Band &band;
    unsigned keys, pads;
    static void send(void *ctx, const apc::Event &e) {
      auto &self = *static_cast<Inlet *>(ctx);
      auto &m = self.band.music;
      unsigned port = e.path == apc::Path::Pads ? self.pads : self.keys;
      for (int t = 0; t < 8; ++t) {
        if (!((e.wet | e.dry) & (1 << t)))
          continue;
        if (e.path == apc::Path::Preview) {
          m.preview(t, {e.a, e.b});
          continue;
        }
        live::pb::Block block;
        block.push({0, e.status, e.a, e.b, 0, m.from[port]});
        if (e.wet & (1 << t))
          live::midiFX(nullptr, block, 0, e.sourceFX());
        live::midiFX(nullptr, block, 0, e.sinkFX(t));
        for (int i = 0; i < block.count; ++i)
          m.note(t, block.events[i]);
      }
    }
  };
  Inlet left{*this, 0, 2}, right{*this, 1, 3};
  apc::Surface a{project, 48000, Inlet::send, &left};
  apc::Surface b{project, 48000, Inlet::send, &right};
  apc::Frame frame = 0;
  Band() {
    music.init();
    project.song = music.song;
    project.context = this;
    project.apply = [](void *ctx, apc::Frame, const apc::State &prior,
                       const apc::State &next) -> const char * {
      auto &band = *static_cast<Band *>(ctx);
      band.update(prior, next);
      return nullptr;
    };
  }
  void update(const apc::State &old, const apc::State &now) {
    auto &m = music;
    auto &s = now.song;
    if (now.silence != old.silence) {
      if (now.paused)
        m.seq.pause();
      else
        m.seq.stop();
      m.quiet();
    }
    m.panic = now.panic;
    m.monitor = now.monitor;
    m.song = s;
    if (s.tempo != old.song.tempo)
      m.seq.tempo(s.tempo * 1000);
    if (memcmp(s.clip, old.song.clip, sizeof s.clip) ||
        memcmp(&s.drums, &old.song.drums, sizeof s.drums)) {
      for (int t = 0; t < 8; ++t)
        for (int p = 0; p < 5; ++p)
          for (int k = 0; k < 32; ++k) {
            for (int d = 0; d < (t ? 1 : live::maxHits); ++d) {
              auto x = s.part(t, p, d).steps[k],
                   y = old.song.part(t, p, d).steps[k];
              if (x.vel != y.vel || x.key != y.key) {
                m.sync(t, p, k);
                break;
              }
            }
          }
    }
    for (int t = 0; t < 8; ++t) {
      if (s.slot[t] != old.song.slot[t] || s.stopped[t] != old.song.stopped[t])
        m.launch(t, s.stopped[t] ? -1 : s.slot[t], true);
      int pending = now.cursor[t].pending;
      if (pending == old.cursor[t].pending)
        continue;
      if (pending == apc::State::none)
        m.cancelLaunch(t);
      else
        m.launch(t, pending);
    }
    // Only the sequencer uses Live's internal graph. Retire its old voices
    // before rewiring, without interrupting either controller's held notes.
    auto &x = s.midi, &y = old.song.midi;
    if (x.wet[2] != y.wet[2] || x.dry[2] != y.dry[2] ||
        x.source[2] != y.source[2] || memcmp(x.sink, y.sink, sizeof x.sink)) {
      for (auto &v : m.voice)
        if (v.src >= 4 && v.src < 12)
          v.down = v.held = false;
      m.wire(false);
    }
    if (now.playing && !old.playing)
      m.seq.play();
  }
  void render(int16_t *pcm, int frames) {
    while (frames > 0) {
      int n = std::min(frames, 64);
      music.render(pcm, n);
      pcm += n * 2;
      frame += n;
      frames -= n;
    }
    for (int i = 0; i < 8; i++) {
      auto h = music.seq.head(i);
      project.cursor[i] = {h.pending, int(h.position / mini::step) % 32,
                           h.position % mini::step >= mini::step / 2};
      project.song.slot[i] = music.song.slot[i];
      project.song.stopped[i] = music.song.stopped[i];
    }
  }
};
