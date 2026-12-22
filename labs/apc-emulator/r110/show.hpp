#pragma once
#include "../r105/answer.hpp"
#include "../r105/r104/bus.hpp"
#include "../r135/browser.hpp"

namespace travel {
using Word = std::atomic<unsigned>;
r101::Digital port;
r97::Speaker<r101::Digital> sink(port);
r101::Ingress<r101::Digital> ingress{sink};
r101::Player<r101::Digital> player(sink);
r105::Answer delta;
halo::Bus link;
r113::PlayerView view;
mmb1::Bank night;
Word verified{}, external{}, library{}, command{}, lights[55]{}, arm{},
    scheduled{};
Word cursor{}, completed{}, crc{}, playing{}, master{}, scene{}, bars[8]{},
    pattern{}, breaks{}, returns{}, conflicts{}, flashHits{}, usbHits{}, page{},
    last{}, cut{}, delayed{};
bool shifted[r96::origins]{};
unsigned sum, barSum, refresh, retry;
enum Action { Live = 1, Library, Show, Flash, USB };

} // namespace travel
#include "check.hpp"
namespace travel {
void init() {
  player.init();
  delta.enabled = mode == 4 || (mode & 1);
  if (delta.enabled)
    link.begin();
  if (mode < 4)
    delayed = time_us_32() + 6000000;
  host.disconnected = [](Origin o) { ingress.disconnect(o); };
  host.observe = [](const r96::Event &e) {
    auto before = sink.stamp();
    auto t = ingress.observe(e);
    if (before.epoch != t.epoch)
      iso.muted = 1;
    return t;
  };
  iso.muted = 1;
}
void media() {
  verified =
      mmb1::decode(disk::night, sizeof disk::night, night) == mmb1::Error::ok;
}
void bind(bool usb) {
  auto &m = player.p.m;
  if (player.showing || m.seq.transport().playing || m.panic)
    return;
  external = usb && verified;
  m.attacks.bind(external ? &night : nullptr,
                 player.bank ? &player.flash : nullptr);
}
template <class E> void switchTo(E &engine, bool target) {
  if (target == bool(library) || engine.panic)
    return;
  engine.stop(false);
  memset(engine.shift, 0, sizeof engine.shift);
  engine.mail.post(target ? r135::Key::Open : r135::Key::Cancel);
  player.showing = false;
  player.rewind();
  memset(player.owner, 0, sizeof player.owner);
  delta.before(player.p.m);
  delta.meters(player.p.m);
  library = target;
}
template <class E> void lock(E &engine) {
  if (!player.service())
    return;
  engine.stop(true);
  delta.before(player.p.m);
  arm = scheduled = command = delayed = 0;
  memset(shifted, 0, sizeof shifted);
  memset(engine.shift, 0, sizeof engine.shift);
}
template <class E> void drain(E &engine, unsigned a) {
  if (a == 1)
    sink.panic();
  lock(engine);
  auto &p = player.p;
  if (a == 2)
    p.m.panic = false;
  unsigned act = command.exchange(0);
  if (!engine.panic) {
    if (delayed && int32_t(time_us_32() - delayed.load()) >= 0) {
      delayed = 0;
      if (mode == 3)
        bind(true);
      act = Show;
    }
    if (act == Live || act == Library)
      switchTo(engine, act == Library);
    if (act == Flash || act == USB)
      bind(act == USB);
    if (scheduled && (!iso.mode || iso.muted))
      scheduled = 0;
    if (!library &&
        (act == Show || (scheduled && iso.frames + 12 >= iso.wait))) {
      scheduled = 0;
      player.start(sink.stamp().epoch);
    }
  }
  host.drain(
      [&](Origin o, unsigned id) {
        shifted[r96::slot(o)] = false;
        player.retire(o, id);
        engine.retire(r96::slot(o));
      },
      [&](const r96::Event &e) {
        if (!sink.accepts({e.epoch}))
          return;
        bool on = (e.status >> 4) == 9 && e.data2;
        bool panel = e.cable == 1;
        unsigned i = r96::slot(e.origin);
        if (panel && e.data1 == 98 &&
            ((e.status >> 4) == 8 || (e.status >> 4) == 9))
          shifted[i] = on;
        if (engine.panic) {
          if (!panel || !e.play || !on || e.data1 != 91)
            return;
          engine.panic = 0;
          p.m.panic = false;
          return;
        }
        if (panel && e.data1 == 98 && !on && !library && !p.shift)
          return;
        if (panel && on && e.data1 == 81) {
          arm = scheduled = delayed = 0;
          iso.muted = 1;
        }
        if (panel && on && shifted[i]) {
          if (e.data1 == 28 && !player.showing) {
            switchTo(engine, !library);
            return;
          }
          if (e.data1 == 91 ||
              (e.data1 == 30 && !library && !p.m.seq.transport().playing)) {
            p.used = true;
            arm = (e.session & ~1u) | unsigned(e.data1 == 30);
            return;
          }
          if (e.data1 == 29 && !library) {
            p.used = true;
            bind(!external);
            return;
          }
        }
        if (library)
          engine.input(e);
        else {
          engine.stats.pc += e.origin == Origin::Pc;
          engine.stats.bravo += e.origin == sim;
          engine.stats.notes += !panel && on;
          engine.stats.pads += panel && on;
          player.dispatch(e);
        }
      },
      64, [&] { return p.m.queued < 16; });
  lock(engine);
}
void render(int16_t *l, int16_t *r) {
  auto &p = player.p;
  auto &m = p.m;
  int16_t pcm[96]{};
  player.score();
  delta.before(m);
  if (!m.panic)
    m.render(pcm, 48);
  delta.meters(m);
  unsigned peak = 0;
  for (unsigned i = 0; i < 48; i++) {
    l[i] = pcm[2 * i];
    r[i] = pcm[2 * i + 1];
    peak = std::max(peak, unsigned(std::max(abs(l[i]), abs(r[i]))));
  }
  if (player.showing) {
    if (player.cursor == 48) {
      sum = ~0u;
      breaks = returns = 0;
    }
    if (player.cursor % 96000 == 48)
      barSum = ~0u;
    barSum =
        samples::update(barSum, reinterpret_cast<uint8_t *>(pcm), sizeof pcm);
    if (!(player.cursor % 96000))
      bars[player.cursor / 96000 - 1] = ~barSum;
    if (player.cursor == 384048 && m.song.stopped[0] && m.song.stopped[1])
      breaks = 384000;
    if (player.cursor == 576048 && !m.song.stopped[0] && !m.song.stopped[1])
      returns = 576000;
    sum = samples::update(sum, reinterpret_cast<uint8_t *>(pcm), sizeof pcm);
    crc = ~sum;
  }
  view.publish(player, delta, peak,
               external      ? r113::Bank::USB
               : player.bank ? r113::Bank::Flash
                             : r113::Bank::Synth);
  // Spread the 55 lamp computations across the same sixteen ticks.
  for (int i = refresh % 16; i < 55; i += 16)
    lights[i] = m.panic ? 0 : p.lamp(i);
  if (!(refresh++ % 16)) {
    flashHits = m.attacks.hits[1];
    usbHits = m.attacks.hits[2];
    page = p.page;
    conflicts = player.conflicts;
    scene = m.scene;
    pattern = m.song.slot[0];
    master = m.song.master;
    playing = m.seq.transport().playing;
    completed = player.completed;
    cursor = player.cursor;
    last = player.showing;
    cut = player.rejected;
  }
}
bool control(const char *s) {
  unsigned n;
  if (!strcmp(s, "audit")) {
    say("R140 files=%u", audit());
  } else if (!strcmp(s, "bars")) {
    say("BARS %08x %08x %08x %08x %08x %08x %08x %08x break=%u return=%u",
        bars[0].load(), bars[1].load(), bars[2].load(), bars[3].load(),
        bars[4].load(), bars[5].load(), bars[6].load(), bars[7].load(),
        breaks.load(), returns.load());
  } else if (!strcmp(s, "panel")) {
    unsigned drops = 0;
    for (auto &counts : host.count)
      drops += counts.drops;
    auto &b = host.count[r96::slot(sim)];
    say("PANEL mode=%u master=%u scene=%u slot=%u conflict=%u drops=%u "
        "stale=%lu tx=%lu completed=%lu busy=%lu retry=%u",
        mode, master.load(), scene.load(), pattern.load(), conflicts.load(),
        drops, host.stale.load(), b.tx, b.completed, b.busy, retry);
  } else if (!strcmp(s, "band")) {
    say("BAND library=%u page=%u flash=%u verified=%u usb=%u romhits=%u "
        "usbhits=%u playing=%u show=%u frame=%u done=%u crc=%08x held=%u "
        "active=%u reject=%u epoch=%lu",
        library.load(), page.load(), player.bank, verified.load(),
        external.load(), flashHits.load(), usbHits.load(), playing.load(),
        last.load(), cursor.load(), completed.load(), crc.load(),
        delta.held.load(), delta.sounding.load(), cut.load(),
        sink.stamp().epoch);
  } else if (!strcmp(s, "delta")) {
    say("DELTA enabled=%u bound=%u asked=%u accepted=%u faults=%u cancelled=%u "
        "ons=%u offs=%u keys=%08x turn=%u",
        delta.enabled.load(), delta.bound.load(), delta.asked.load(),
        delta.accepted.load(), delta.faults.load(), delta.cancelled.load(),
        delta.ons.load(), delta.offs.load(), delta.keys.load(),
        delta.turnFrames.load());
  } else if (numbers(s, "worker", n) && n < 2 && !playing &&
             (mode == 4 || (mode & 1))) {
    delta.enabled = n;
    say("WORKER %u", n);
  } else {
    unsigned code = !strcmp(s, "live")      ? Live
                    : !strcmp(s, "library") ? Library
                    : !strcmp(s, "show")    ? Show
                    : !strcmp(s, "flash")   ? Flash
                    : !strcmp(s, "usb")     ? USB
                                            : 0;
    if (!code)
      return false;
    command = code;
    say("REQUEST %u", code);
  }
  return true;
}
} // namespace travel
