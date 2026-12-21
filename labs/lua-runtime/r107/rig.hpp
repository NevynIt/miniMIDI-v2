#pragma once
#include "player.hpp"
#include <new>

// Digital-only R105 panel and instrument path. No USB, PIO or audio devices.
namespace test {
enum Mode { Stock, Show, Hand, Blank, Free };
struct Rig {
  r101::Digital io;
  r97::Speaker<r101::Digital> sink{io};
  r101::Ingress<r101::Digital> ingress{sink};
  r101::Player<r101::Digital> player{sink};
  live::Panel &p = player.p;
  live::Music &m = p.m;
  unsigned frame = 0, hash = 2166136261u, attacks = 0, peak = 0;
  unsigned gap = 0, voices = 0;
  Mode mode = Show;
  int16_t pcm[96]{};
  explicit Rig(bool flash = true) {
    if (flash)
      player.init();
    else
      player.init(nullptr, 0);
  }
  void send(int c, int status, int a, int b) {
    r96::Event e{r96::Origin::Replay, uint8_t(c), uint8_t(status), uint8_t(a), uint8_t(b), false, 0, 3,
                 frame / 48 * 1000};
    auto ticket = ingress.observe(e);
    e.epoch = ticket.epoch;
    e.play = ticket.play;
    player.service();
    player.dispatch(e);
    player.service();
  }
  void tap(int note) {
    send(1, 144, note, 127);
    send(1, 128, note, 0);
  }
  void shift(int note) {
    send(1, 144, 98, 127);
    tap(note);
    send(1, 128, 98, 0);
  }
  void choose(bool second) {
    if (p.page != live::Home) tap(98);
    tap(second ? 1 : 0);
  }
  void play(Mode run) {
    mode = run;
    if (run == Stock || run == Show)
      shift(93);
    else
      tap(91);
  }
  void render() {
    if (mode == Hand || mode == Blank) {
      if (frame == r107::stop)
        tap(81);
      else if (frame < r107::stop)
        r107::cue(frame, [this](int c, int status, int a, int b) {
          if (mode != Blank || c != 1 || (a != 64 && a != 65)) send(c, status, a, b);
        });
    }
    player.render(pcm);
    unsigned n = 0;
    for (auto &v : m.voice)
      n += v.held || v.down;
    voices = std::max(voices, n);
    for (int t = 0; t < 8; ++t) {
      auto &b = m.patch.block(m.to[t]);
      for (int i = 0; i < b.count; ++i)
        if (b.events[i].attack()) {
          ++attacks;
          if (t <= 1 && frame >= 4 * r107::bar && frame < 6 * r107::bar) ++gap;
        }
    }
    for (auto s : pcm) {
      hash = (hash ^ uint16_t(s)) * 16777619u;
      peak = std::max(peak, unsigned(std::abs(int(s))));
    }
    frame += 48;
  }
};
} // namespace test
