#pragma once
#include "../r135/reader134.hpp"
namespace live136 {
using namespace r135;
struct Catalog {
  const char *resolve(unsigned i) { return i && i <= lib::count ? lib::path(i - 1) : nullptr; }
};
// Source tokens are interned relative paths. A folder token names the
// prefix ending at a slash of the first matching source path.
struct Provider : Reader134<Catalog> {
  live136::Program *target{};
  unsigned elapsed = 0, loadedSectors = 0, raw = 0, gesture = 0;
  bool missing = false;
  void begin(Query ask, Page &out, live136::Program *dst, u32) {
    q = ask;
    page = &out;
    target = dst;
    index = q.op == Op::List ? q.at.row / pageSize * pageSize : 0;
    io = disk::files.io();
    gesture = engine.mail.generation;
  }
  void cancel() {
    target = nullptr;
    page = nullptr;
  }
  Notice directory() {
    auto &p = *page;
    p.first = index;
    p.total = p.count = 0;
    const unsigned loc = q.at.folder;
    const unsigned prefix = loc & 1023u;
    const char *parent = loc ? lib::path((loc >> 10) - 1) : "";
    for (unsigned i = 0; i < lib::count; i++) {
      const char *file = lib::path(i);
      if (strncmp(file, parent, prefix))
        continue;
      auto name = file + prefix;
      auto slash = strchr(name, '/');
      unsigned token = i + 1;
      auto kind = lib::entries[i].sf ? Kind::SF2 : Kind::DS;
      if (slash) {
        unsigned len = slash - file + 1;
        bool duplicate = false;
        for (unsigned j = 0; j < i; ++j)
          if (!strncmp(file, lib::path(j), len)) {
            duplicate = true;
            break;
          }
        if (duplicate)
          continue;
        kind = Kind::Folder;
        token = (token << 10) | len;
      }
      if (p.total++ < index || p.count == pageSize)
        continue;
      auto &it = p.items[p.count++];
      it.id = {token, 0, 0, 0, kind};
      snprintf(it.name, sizeof it.name, "%.*s",
               int(std::min<size_t>(71, slash ? slash - name : strlen(name))), name);
    }
    return {q.generation, State::Done, 100, q.at.row};
  }
  Notice poll(u32) {
    if (!disk::online)
      return {q.generation, State::Missing};
    if (q.op != Op::Load) {
      if (!q.at.folder || q.at.folder >= 1024)
        return directory();
      return presets();
    }
    if (missing) {
      missing = false;
      return {q.generation, State::Missing};
    }
    auto name = catalog.resolve(q.id.source);
    if (!target || !name)
      return {q.generation, State::BadPath};
    auto &s = target->data;
    auto t = time_us_32(), before = disk::sectors;
    auto &c = engine.slots[&engine.slots[0].program == target ? 0 : 1];
    auto e = c.stream.load(s, name, q.id.ordinal, q.generation);
    elapsed = time_us_32() - t;
    loadedSectors = disk::sectors - before;
    raw = unsigned(e);
    if (e != r134::Error::ok)
      return {q.generation, translate(e)};
    target->id = q.id;
    target->count = s.s.zones;
    target->reduced = s.s.warnings;
    target->solo = engine.solo;
    s.player.limit = target->solo ? 1 : 8;
    s.player.whole = !target->solo;
    target->reduced |= target->solo;
    target->bytes = target->full = 0;
    target->crc = ~0u;
    for (unsigned i = 0; i < s.s.zones; ++i) {
      target->bytes += s.player.cache.starts[i].limit * s.player.index.zones[i].stride();
      target->full += s.resident(i);
      auto &prefix = s.player.cache.starts[i];
      target->crc =
          samples::update(target->crc, prefix.data, prefix.limit * s.player.index.zones[i].stride());
    }
    return {q.generation, State::Done, 100};
  }
} provider;
Browser<Provider, Engine> browser(engine, provider);
r113::View view;
r113::Screen oled;
r113::PicoBus wire;
r96::Lamps real;
bool still;
unsigned option;
unsigned proof;
void options() {
  unsigned which = engine.window;
  if (which == option)
    return;
  option = which;
  constexpr unsigned limits[][2] = {{0, 127}, {48, 75}, {60, 60}, {84, 84}, {36, 36}, {21, 21}};
  lib::reader.lo = limits[which][0];
  lib::reader.hi = limits[which][1];
}
void display() {
  auto t = time_us_32();
  static unsigned updated;
  if (t - updated > 20000) {
    updated = t;
    view = {};
    if (engine.panic)
      view.mode = r113::Mode::Panic;
#ifdef APC_R110
    else if (!travel::library)
      view=travel::view.read(host.online(Origin::Apc),host.online(sim));
#endif
    else {
      auto now = browser.now, shifted = browser.shifted;
      if (still)
        browser.now = browser.shifted = 0;
      browser.paint(view);
      browser.now = now;
      browser.shifted = shifted;
      if (auto *it = browser.current(); it && it->id.kind == Kind::DS)
        view.inverse |= 0xc0;
      if (still)
        strcpy(view.line[0], "R136    USB LIBRARY");
      if (!browser.current())
        strcpy(view.line[7], "SAW");
      if (lib::scanning)
        snprintf(view.line[5], 22, "SCAN %u SF2 %u DS", lib::sf, lib::ds);
      if (browser.state == PhaseUI::Loading)
        snprintf(view.line[5], 22, "LOAD %lus   CANCEL 7", ((t - browser.stamp) / 1000000) % 100);
      if (!disk::online)
        strcpy(view.line[5], "USB NOT READY");
      else if (lib::over)
        strcpy(view.line[5], "INDEX FULL");
      else if ((engine.solo || lib::reader.lo || lib::reader.hi != 127) &&
               browser.state == PhaseUI::Browse)
        snprintf(view.line[5], 22, "NEXT %u-%u  %u VOICE", lib::reader.lo, lib::reader.hi,
                 engine.solo ? 1 : 8);
      else if (auto selected = engine.selected.load();
               selected && engine.slots[selected - 1].program.solo && browser.state == PhaseUI::Ready)
        strcpy(view.line[5], "READY 1 VOICE  LESS");
    }
  }
  oled.poll(wire, t, view);
}
// Top four rows enumerate this page. Bottom row is always navigation.
Packet lamp(unsigned i) {
#ifdef APC_R110
  if(!travel::library && !engine.panic) {
    unsigned v=travel::lights[i];
    return v?live::panelPacket(i,v):Packet{0x19,0x90,uint8_t(live::noteAt(i)),0};
  }
#endif
  unsigned f = engine.mail.lamps;
  unsigned n = i < 40    ? (4 - i / 8) * 8 + i % 8
               : i < 48  ? 64 + i - 40
               : i < 53  ? 82 + i - 48
               : i == 53 ? 91
                         : 93;
  unsigned val = 0;
  if (!engine.panic) {
    if (i < 32)
      val = i >= (f & 63)           ? 0
            : i == ((f >> 6) & 63)  ? (i == ((f >> 12) & 63) ? 21 : 3)
            : i == ((f >> 12) & 63) ? 23
                                    : 41;
    else if (i < 40) {
      const unsigned row[] = {
          (f >> 28) & 1, (f >> 26) & 1, (f >> 27) & 1, (f >> 25) & 1, (f >> 25) & 1, 1, 1, 1};
      val = row[i - 32] ? (i == 39 ? 21 : i == 38 ? 5 : 37) : 0;
    } else
      val = i < 44;
  }
  return {0x19, uint8_t(i < 40 ? (i == 39 && (f & (1 << 24)) ? 0x9d : 0x95) : 0x90), uint8_t(n),
          uint8_t(val)};
}
void service() {
  host.poll();
#ifdef APC_R110
  travel::delta.wire.poll(travel::link);
#endif
  rack::poll();
  watchdog_update();
  if (tud_mounted()) {
    if (!host.online(Origin::Pc))
      host.pc();
    Packet p;
    for (int i = 0; i < 32 && tud_midi_packet_read(p.data()); ++i)
      host.receive(host.session(Origin::Pc), p, time_us_32());
  } else if (host.online(Origin::Pc))
    host.detach(host.session(Origin::Pc));
  static unsigned last;
  if (time_us_32() - last > 1000) {
    last = time_us_32();
    if (engine.panic)
      proof = 0;
    if (proof)
      screen.paint(host, sim, [](unsigned i) { return duet::light(i, proof % 2); });
    else
      screen.paint(host, sim, lamp);
    real.paint(host, Origin::Apc, lamp);
  }
  display();
}
bool pump(uint32_t) {
  service();
  // Finish a bounded burst for sounding voices before the next
  // directory lookup. FatFs is never re-entered from a disk callback.
  for (unsigned i = 0; i < 4; i++) {
    if (!engine.slots[0].job && !engine.slots[1].job)
      break;
    refill();
    service();
  }
  return disk::online && !engine.panic &&
         (!browser.reading ||
          (provider.gesture == engine.mail.generation && time_us_32() - browser.stamp < 12000000));
}
void browse() {
  options();
  if (!browser.shown) {
    browser.shown = true;
    browser.list();
  }
  static unsigned old;
  if (old != lib::count && !browser.busy() && !browser.reading &&
      !browser.path[browser.depth].presets) {
    browser.list();
    old = lib::count;
  }
  browser.poll(time_us_32());
}
// Rehearsal shortcut follows the same path and Enter sequence as cable 1.
void jump(unsigned i, unsigned j) {
  browser.stopRead();
  browser.generation = engine.mail.generation;
  browser.depth = 0;
  browser.loc() = {};
  browser.list();
  browser.poll(time_us_32());
  while (browser.focus() && browser.depth < depthLimit) {
    bool found = false;
    for (unsigned k = 0; k < browser.page.count; ++k) {
      auto &it = browser.page.items[k];
      auto f = it.id.source;
      if (it.id.kind == Kind::Folder) {
        if (strncmp(lib::path(i), lib::path((f >> 10) - 1), f & 1023))
          continue;
      } else if (f != i + 1)
        continue;
      browser.loc().row = browser.page.first + k;
      browser.enter(it);
      found = true;
      break;
    }
    if (!found) {
      if (browser.page.first + browser.page.count == browser.page.total)
        break;
      browser.loc().row = browser.page.first + browser.page.count;
      browser.list();
    } else if (browser.state == PhaseUI::Waiting)
      return;
    else if (browser.path[browser.depth].presets) {
      browser.loc().row = j;
      browser.list();
      browser.poll(time_us_32());
      if (auto *it = browser.focus())
        browser.enter(*it);
      return;
    }
    browser.poll(time_us_32());
  }
  browser.fail(State::Missing);
}
void state() {
  unsigned i = engine.selected;
  auto *p = i ? &engine.slots[i - 1].program : nullptr;
  auto *f = browser.focus();
  say("UI active=%u id=%u ord=%u zones=%u full=%u bytes=%u warn=%u us=%u sectors=%u phase=%u error=%u "
      "raw=%u row=%lu total=%lu depth=%u kind=%u oled=%lu faults=%lu panic=%u one=%u prefix=%08x",
      i, p ? unsigned(p->id.source - 1) : 999, p ? p->id.ordinal : 0, p ? p->count : 0, p ? p->full : 0,
      p ? p->bytes : 0, p ? p->data.s.warnings : 0, provider.elapsed, provider.loadedSectors,
      unsigned(browser.state), unsigned(browser.error), provider.raw, browser.loc().row,
      browser.page.total, browser.depth, f ? unsigned(f->id.kind) : 9, oled.frames, oled.faults,
      engine.panic.load(), p ? p->solo : 0, p ? ~p->crc : 0);
}
bool control(const char *s) {
  unsigned i, j;
#ifdef APC_R110
  if (!strcmp(s,"route")) {
    char rows[96]{};
    unsigned at=0;
    for(unsigned k=0;k<=browser.depth && at+12<sizeof rows;k++)
      at+=snprintf(rows+at,sizeof rows-at," %lu",browser.path[k].at.row);
    say("ROWS%s",rows);
    return true;
  }
  if (!travel::library && numbers(s,"load",i,&j))return false;
#endif
  if (!strcmp(s, "ui"))
    state();
  else if (numbers(s, "still", i) && i < 2) {
    still = i;
    say("STILL %u", i);
  } else if (numbers(s, "proof", i) && i <= 2) {
    proof = i;
    screen = {};
    say("PROOF %u", i);
  } else if (numbers(s, "solo", i) && i < 2) {
    engine.solo = i;
    say("SOLO %u", i);
  } else if (!strcmp(s, "miss")) {
    provider.missing = true;
    say("MISS once");
  } else if (numbers(s, "load", i, &j) && i < lib::count && !engine.panic && !iso.mode) {
    jump(i, j);
    say("SELECT id=%u ord=%u", i, j);
  } else if (!strcmp(s, "panic") || !strcmp(s, "play") || !strcmp(s, "clear")) {
    if (!strcmp(s, "clear"))
      reads = {};
    engine.action = !strcmp(s, "panic") ? 1 : !strcmp(s, "play") ? 2 : 3;
    say("OK");
  } else if (!strcmp(s, "meter")) {
    engine.report = 1;
    auto t = time_us_32();
    while (engine.report && time_us_32() - t < 5000)
      tight_loop_contents();
    if (engine.report) {
      say("ERR core");
      return true;
    }
    auto &v = engine.snapshot;
    say("PCM ms=%u notes=%u hits=%u pads=%u pc=%u sim=%u nz=%u stereo=%u peak=%u hash=%08x first=%u "
        "max=%u late=%u active=%u high=%u tail=%u pedal=%u held=%u regions=%08x last=%u unmapped=%u "
        "refused=%u missing=%u starved=%u clipped=%u steals=%u dropped=%u read=%u sectors=%u calls=%u "
        "worst=%u failed=%u irq=%u over=%u fail=%u",
        v.ticks, v.notes, v.hits, v.pads, v.pc, v.bravo, v.nz, v.diff, v.peak, v.hash, v.first,
        v.maxCost, v.late, v.active, v.high, v.tail, v.pedal, v.held, v.regions, v.last, v.unmapped,
        v.refused, v.missing, v.starved, v.clips, v.steals, v.dropped, reads.bytes, reads.sectors,
        reads.calls, reads.maxUs, reads.failed, irq.max, irq.late, irq.fail);
  } else
    return false;
  return true;
}
} // namespace live136
namespace lib {
r134::Reader &reader = live136::provider.reader;
r134::Selection &meta = live136::provider.inactive;
samples::Index &idx = live136::provider.map;
} // namespace lib
