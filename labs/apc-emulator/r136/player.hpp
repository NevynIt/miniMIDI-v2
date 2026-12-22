#pragma once
#include "../r135/browser.hpp"
#include "pico/multicore.h"
namespace live136 {
using r135::Key;
using r135::Phase;
using Word = std::atomic<unsigned>;
#include "cursors.hpp"
struct Program {
  r134::Slot data;
  r135::Identity id{};
  unsigned count = 0, bytes = 0, full = 0, crc = 0;
  bool solo = false;
  bool reduced = false, shortened = false;
  bool valid(r135::Identity want) const {
    auto &s = data.s;
    return id == want && data.ready && count && s.ordinal == id.ordinal &&
           !strcmp(s.path, lib::path(id.source - 1)) &&
           (id.kind == r135::Kind::DS || (s.info.bank == id.bank && s.info.program == id.program));
  }
};
struct Channel {
  std::atomic<Phase> phase{Phase::Free};
  unsigned generation = 0;
  Program program;
  // 0 audio-owned idle, 1 loader-owned read, 2/3 completed or failed.
  Word job{};
  samples::Request req{};
  uint8_t bytes[r134::Chunk];
  Cursors stream;
  void submit() {
    auto &s = program.data;
    if (!job.load() && s.player.request()) {
      req = s.player.cache.request;
      job.store(1);
    }
  }
  void collect() {
    auto status = job.load();
    auto &s = program.data;
    if (status >= 2) {
      if (status != 2 || !s.supply(s.s.generation, req, bytes))
        s.discard(s.s.generation, req);
      job.store(0);
    }
  }
};
struct Meter {
  unsigned ticks, notes, pads, pc, bravo, peak, nz, diff, hash, first, stamp, maxCost, late, active,
      high, tail, pedal, hits, regions, missing, starved, clips, steals, dropped, unmapped, last,
      refused, held;
};
struct Engine {
  Channel slots[2];
  Word selected{}, window{}, solo{}, panic{}, action{}, report{}, master{92};
  r135::Mail mail;
  r134::Stage stage;
  Meter stats{}, snapshot{};
  bool shift[r96::origins]{}, pedal[r96::origins]{};
  struct Hold {
    unsigned owner;
    bool down;
  };
  Hold holds[128]{};
  bool builtin = false;
  unsigned tone = 0, cycle = 0, bank[r96::origins]{};
  void stop(bool lock) {
    stage.panic();
    tone = 0;
    for (auto &h : holds)
      h = {};
    for (auto &b : pedal)
      b = false;
    if (lock) {
      builtin = false;
      iso.muted = 1;
      panic = 1;
      mail.post(Key::Panic);
    }
  }
  void retire(unsigned o) {
    for (unsigned k = 0; k < 128; k++)
      if (holds[k].owner == o + 1) {
        stage.off(k);
        holds[k] = {};
        if (tone == k + 1)
          tone = 0;
      }
    pedal[o] = shift[o] = false;
    bank[o] = 0;
  }
  void input(const r96::Event &e) {
    unsigned o = r96::slot(e.origin), cmd = e.status >> 4, n = e.data1, v = e.data2;
    stats.pc += e.origin == Origin::Pc;
    stats.bravo += e.origin == sim;
    bool on = cmd == 9 && v;
    if (e.cable == 1) {
      if (n == 98 && (cmd == 8 || cmd == 9)) {
        shift[o] = on;
        return;
      }
      if (on && n == 81 && shift[o]) {
        stop(true);
        return;
      }
      if (on && n == 91) {
        panic = 0;
        return;
      }
      if (panic.load())
        return;
      if (cmd == 11) {
        int d = v < 64 ? int(v) : int(v) - 128;
        if (!d)
          return;
        if (n == 51 || n == 52) {
          if (n == 51)
            window = std::clamp(int(window.load()) + (d > 0 ? 1 : -1), 0, 5);
          else
            solo = d > 0;
          mail.post(Key::Move, 0);
        } else if (n == 55)
          master = std::clamp(int(master.load()) + d, 0, 127);
        else if (n >= 48 && n <= 50 && d)
          mail.post(n == 48 ? Key::Move : n == 49 ? Key::Page : Key::Bank, d);
      } else if (on) {
        ++stats.pads;
        if (n >= 8 && n < 40)
          mail.post(Key::Pick, (4 - int(n / 8)) * 8 + n % 8);
        else if (n < 8) {
          constexpr Key row[] = {Key::Back, Key::Page,    Key::Page,   Key::Bank,
                                 Key::Bank, Key::Builtin, Key::Cancel, Key::Enter};
          if (n == 5) {
            stop(false);
            builtin = true;
          }
          mail.post(row[n], n == 1 || n == 3 ? -1 : 1);
        } else if (n >= 64 && n <= 67)
          mail.post(n == 66 ? Key::Back : n == 67 ? Key::Enter : Key::Move, n == 64 ? -1 : 1);
        else if (n == 81)
          stop(false);
      }
      return;
    }
    if (panic.load())
      return;
    if (cmd == 11) {
      if (n == 64) {
        pedal[o] = v >= 64;
        if (!pedal[o])
          for (unsigned k = 0; k < 128; ++k)
            if (holds[k].owner == o + 1 && !holds[k].down) {
              stage.off(k);
              holds[k] = {};
              if (tone == k + 1)
                tone = 0;
            }
      } else if (n == 120 || n == 123)
        retire(o);
      else if (n == 0)
        bank[o] = v << 7;
      else if (n == 32)
        bank[o] = (bank[o] & ~127u) | v;
      return;
    }
    if (cmd == 12) {
      mail.post(Key::Program, (bank[o] << 7) | n);
      return;
    }
    if (cmd != 9 && cmd != 8)
      return;
    auto &h = holds[n];
    if (on) {
      if (builtin)
        return;
      if (h.owner && h.owner != o + 1) {
        ++stats.refused;
        return;
      }
      if (h.owner)
        stage.off(n);
      h = {o + 1, true};
      ++stats.notes;
      if (!stats.stamp)
        stats.stamp = e.us;
      if (auto *s = stage.current) {
        auto &p = s->player;
        auto before = p.stats.attacks;
        stage.note(n, v);
        if (p.stats.attacks == before)
          ++stats.unmapped;
        else {
          stats.last = p.lastRegion;
          stats.regions |= 1u << (p.lastRegion % 32);
        }
      } else {
        tone = n + 1;
        cycle = 0;
      }
    } else if (h.owner == o + 1) {
      h.down = false;
      if (!pedal[o]) {
        stage.off(n);
        h = {};
        if (tone == n + 1)
          tone = 0;
      }
    }
  }
  void tick() {
    unsigned t = time_us_32();
    for (auto &c : slots)
      c.collect();
    unsigned a = action.exchange(0);
    if (a == 1)
      stop(true);
    if (a == 2)
      panic = 0;
    if (a == 3) {
      stats = {};
      for (auto s : {stage.current, stage.tail})
        if (s)
          s->player.stats = {};
    }
#ifdef APC_R110
    travel::drain(*this,a);
#else
    host.drain([&](Origin o, uint32_t) { retire(r96::slot(o)); },
               [&](const r96::Event &e) { input(e); });
#endif
    if (auto *s = stage.retire())
      for (auto &c : slots)
        if (&c.program.data == s)
          c.phase = Phase::Free;
    if (builtin && !stage.tail) {
      builtin = false;
      if (stage.current) {
        stage.tail = stage.current;
        stage.current = nullptr;
        slots[selected.exchange(0) - 1].phase = Phase::Ringing;
      }
    }
    for (unsigned i = 0; i < 2; ++i) {
      auto &c = slots[i];
      if (c.phase != Phase::Offered)
        continue;
      if (panic.load() || c.generation != mail.generation.load()) {
        c.phase = Phase::Free;
        continue;
      }
      if (!stage.activate(c.program.data, c.program.data.s.generation))
        continue;
      tone = 0;
      auto old = selected.exchange(i + 1);
      if (old)
        slots[old - 1].phase = Phase::Ringing;
      c.phase = Phase::Current;
    }
    int16_t l[48], r[48], pcm[96];
    unsigned gain = master.load();
#ifdef APC_R110
    if(!travel::library) {
      travel::render(l,r);
      gain=127;
    } else
#endif
    stage.render48(l, r);
    for (int i = 0; i < 48; ++i) {
      if (tone && !stage.current) {
        cycle += unsigned(440.0f * 89478.485f) * samplesPitch(tone - 1) / 65536ull;
        l[i] = r[i] = int(cycle >> 19) - 4096;
      }
      int x = l[i] * int(gain) / 127, y = r[i] * int(gain) / 127;
      stats.peak = std::max(stats.peak, unsigned(std::max(abs(x), abs(y))));
      if (x || y) {
        if (stats.stamp && !stats.first)
          stats.first = time_us_32() - stats.stamp + i * 1000 / 48;
        ++stats.nz;
        stats.diff += x != y;
        stats.hash = (stats.hash * 16777619u) ^ ((unsigned(uint16_t(x)) << 16) | uint16_t(y));
      }
      pcm[2 * i] = x / 128;
      pcm[2 * i + 1] = y / 128;
    }
    if (!panic.load() && iso.mode && !iso.muted && iso.frames + 12 >= iso.wait &&
        iso.produced - iso.consumed < ringSize)
      publish(iso.produced, pcm);
    unsigned voices = !!tone;
    for (auto &c : slots)
      if (c.phase == Phase::Current || c.phase == Phase::Ringing) {
        auto &p = c.program.data.player;
        auto &s = p.stats;
        voices += p.active();
        stats.hits += s.attacks;
        stats.missing += s.missing;
        stats.starved += s.starved;
        stats.clips += s.clipped;
        stats.steals += s.steals;
        stats.dropped += s.dropped;
        s = {};
        if (!panic.load())
          c.submit();
      }
    stats.active = voices;
    stats.high = std::max(voices, stats.high);
    ++stats.ticks;
    auto cost = time_us_32() - t;
    stats.maxCost = std::max<unsigned>(stats.maxCost, cost);
    stats.late += cost >= 1000;
    if (report.load()) {
      stats.tail = stage.tail ? stage.tail->player.active() : 0;
      stats.pedal = stats.held = 0;
      for (auto b : pedal)
        stats.pedal += b;
      for (auto h : holds)
        stats.held += h.owner != 0;
      snapshot = stats;
      report = 0;
    }
  }
  static uint64_t samplesPitch(unsigned n) {
    constexpr unsigned step[] = {65536, 69433, 73562,  77936,  82570,  87480,
                                 92682, 98193, 104032, 110218, 116772, 123715};
    return (uint64_t(step[(n + 3) % 12]) << ((n + 3) / 12)) >> 6;
  }
} engine;
alignas(8) uint32_t musicStack[1792];
void music() {
  unsigned next = time_us_32();
  while (true) {
    while (int32_t(time_us_32() - next) < 0) {
      // Return a completed page immediately. Waiting for the next millisecond
      // costs one full frame per transaction and can empty the streaming queue.
      for (auto &c : engine.slots)
        if (c.job.load() >= 2) {
          c.collect();
          if (!engine.panic.load())
            c.submit();
        }
      tight_loop_contents();
    }
    next += 1000;
    engine.tick();
  }
}
struct Reads {
  unsigned bytes, sectors, calls, maxUs, failed;
};
Reads reads;
void refill() {
  for (auto &c : engine.slots)
    if (c.job.load() == 1) {
      auto t = time_us_32(), sectors = disk::sectors;
      bool ok = disk::online && !engine.panic && c.program.data.s.read(c.stream.io(), c.req, c.bytes);
      reads.sectors += disk::sectors - sectors;
      reads.maxUs = std::max<unsigned>(reads.maxUs, time_us_32() - t);
      if (ok) {
        ++reads.calls;
        reads.bytes += c.req.size;
      } else
        ++reads.failed;
      c.job = ok ? 2 : 3;
    }
}
} // namespace live136
