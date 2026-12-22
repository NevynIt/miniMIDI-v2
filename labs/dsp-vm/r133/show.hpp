// R112 alpha.cpp includes this after defining the host, MIDI and CDC reply
// path.
#pragma once
#include "part.hpp"
#include "pico/multicore.h"
#include "sectors.hpp"
#include "storage.hpp"
#include <atomic>
#include <new>
namespace r35 {
alignas(1024) uint8_t arena[Pages * Page];
}
namespace store {
static atlas::MappedFolder folder;
static bool prepare() {
  if (!preload())
    return false;
  auto &b = usb_bank::boot;
  b.service = ioPump;
  b.open = true;
  b.started = ms();
  auto &fs = b.fs;
  DWORD vol = 0;
  static atlas::Stage stage;
  approved = f_mount(&fs, "", 1) == FR_OK && fs.fs_type == FS_FAT16 &&
             fs.volbase == 32 && fs.database == 544 && fs.csize == 64 &&
             f_getlabel("", nullptr, &vol) == FR_OK && vol == 0xb470241c &&
             folder.prepare(1, 1, b.capacity, stage) == atlas::Status::Ok &&
             b.open && !lost;
  if (!approved) {
    b.open = false;
    folder.detach();
  }
  return approved;
}
} // namespace store
extern "C" void *_sbrk(int);
namespace show {
using namespace atlas;
#include "locations.hpp"
static const uint8_t *const rom =
    reinterpret_cast<const uint8_t *>(0x10400000u);
struct Flash {
  unsigned row = None;
  bool ok = false;
  bool mount() const { return ok; }
  unsigned generation() const { return ok ? 2 : 0; }
  bool index(unsigned id, Row &dest) {
    if (id >= Objects || !ok)
      return false;
    row = id;
    memcpy(&dest, rom + pos[1] + sizeof(Row) * id, sizeof dest);
    return true;
  }
  bool fetch(const char *name, void *dest, unsigned n) {
    if (!ok)
      return false;
    unsigned i = !strcmp(name, "manifest.json") ? 0 : row + 2;
    if (i >= Objects + 2 || pos[i + 1] - pos[i] != n)
      return false;
    memcpy(dest, rom + pos[i], n);
    return true;
  }
};
static Flash flash;
static tour::Music take;
static std::atomic_uint state{}, mail{}, progress{};
enum { Idle, Playing, Stopping };
enum { Free, Queued, Done };
static unsigned source, step, voices, endTick;
static bool synced;
static Library::Ticket ticket;
static Status result;
static unsigned delayed, received, ioUs, reads, fetchUs;
// Measure row and module transport separately from digest and ABI validation.
template <class M> struct Timed {
  M &media;
  unsigned generation() const { return media.generation(); }
  bool index(unsigned i, Row &row) {
    auto t = time_us_32();
    bool ok = media.index(i, row);
    fetchUs += time_us_32() - t;
    return ok;
  }
  bool fetch(const char *name, void *dest, unsigned n) {
    auto t = time_us_32();
    bool ok = media.fetch(name, dest, n);
    fetchUs += time_us_32() - t;
    return ok;
  }
};
struct Mark {
  unsigned k, id, start, fetch, verified, disk, io, link, commit, elapsed,
      active, evicted;
};
static Mark line[140];
struct Stats {
  unsigned lines, busy, firstBusy, late, firstLate, over, maxUs, work, link, boundary,
      prep, evicted, panic, fail, cancel, errors, tail;
};
static Stats st;
static bool busy() { return state.load() != Idle; }
static void stop() {
  store::r.active = 0;
  unsigned expected = Playing;
  state.compare_exchange_strong(expected, Stopping);
}
static void service() {
  // One MSC request at a time. A new Atlas ticket wins once the
  // current background read finishes. Never overlap transfers.
  if (store::r.bad || store::r.errors || store::lost) {
    store::approved = false;
    store::folder.detach();
    store::r.active = 0;
  }
  if (mail.load() != Queued ||
      (store::r.pending && store::approved && state.load() == Playing)) {
    store::pumpRead();
    return;
  }
  auto &b = take.p.bank;
  auto &disk = usb_bank::boot;
  if (delayed && int32_t(time_us_32() - delayed) < 0 && state.load() == Playing)
    return;
  unsigned t = time_us_32();
  Timed<Flash> x{flash};
  Timed<MappedFolder> y{store::folder};
  fetchUs = 0;
  if (state.load() != Playing || (delayed && ticket.id == 126)) {
    result = Status::Missing;
    delayed = 0;
  } else if (source == 1)
    result = b.stage.get(x, ticket.id);
  else if (source == 2 && store::approved && !store::lost) {
    auto n = disk.reads;
    disk.started = store::ms();
    result = b.stage.get(y, ticket.id);
    reads = disk.reads - n;
    if (!disk.open || store::lost) {
      result = Status::Missing;
      store::approved = false;
      store::r.active = 0;
    }
  } else
    result = Status::Missing;
  delayed = 0;
  ioUs = time_us_32() - t;
  received = time_us_32();
  mail.store(Done);
}
static void transfer(unsigned k) {
  auto &b = take.p.bank;
  // Explicit injection: a missing root and then a response later than
  // cancellation.
  bool issueFault = (k == 960 || k == 1100);
  if (k == 1150 && b.object == 125) {
    b.cancel();
    ++st.cancel;
  }
  if (mail.load() == Done) {
    auto &m = line[st.lines - 1];
    m.io += ioUs;
    m.fetch += fetchUs;
    m.disk += reads;
    m.verified = received - m.start;
    unsigned t = time_us_32();
    auto rc = b.finish(ticket, result);
    unsigned dt = time_us_32() - t;
    m.link += dt;
    st.link = std::max(st.link, dt);
    if (rc == Status::Missing)
      ++st.fail;
    else if (rc != Status::Ok && rc != Status::Cancelled)
      ++st.errors;
    mail.store(Free);
  }
  auto id = tour::Music::selection(k, step);
  if (issueFault)
    id = k == 960 ? 124 : 123;
  if (id != None) {
    if (b.request(id, k) != Status::Ok) {
      if (!st.busy++)
        st.firstBusy = k;
    } else {
      auto &m = line[st.lines++];
      m = {};
      m.k = k;
      m.id = id;
      m.start = time_us_32();
    }
  }
  if (b.ready) {
    auto &m = line[st.lines - 1];
    auto t = time_us_32();
    b.commit(k);
    m.commit = time_us_32() - t;
    m.elapsed = time_us_32() - m.start;
    m.active = k;
    m.evicted = b.evictions;
    st.boundary = std::max(st.boundary, m.commit);
  }
  if (b.pending() && mail.load() == Free) {
    ticket = b.begin();
    if (ticket.id == None)
      return;
    reads = 0;
    delayed = issueFault ? time_us_32() + (k == 960 ? 1 : 120000) : 0;
    mail.store(Queued);
  }
}
static void render() {
  for (;;) {
    if (state.load() == Idle) {
      tight_loop_contents();
      continue;
    }
    auto &p = take.p;
    auto &b = p.bank;
    unsigned due = time_us_32() + 1000;
    for (unsigned k = 0; k < endTick && state.load() == Playing; ++k) {
      while (int32_t(time_us_32() - due) < 0 && state.load() == Playing)
        tight_loop_contents();
      if (state.load() != Playing)
        break;
      unsigned at = time_us_32();
      p.retire();
      if (source)
        transfer(k);
      unsigned ready = time_us_32();
      if (k == 2000 + 126 * step && b.evictions && b.find(2) == None)
        st.evicted = 1;
      take.audio(k, step, voices, !source);
      if (take.late && !st.firstLate)
        st.firstLate = k;
      if (synced) {
        int16_t zero[96]{};
        publish(k, zero);
      }
      unsigned now = time_us_32();
      st.maxUs = std::max(st.maxUs, now - at);
      st.work = std::max(st.work, now - ready);
      st.prep = std::max(st.prep, ready - at);
      st.over += now - at > 1000;
      due += 1000;
      st.late += int32_t(now - due) > 0;
      progress.store(k + 1);
    }
    // Never retire a staging slot while core 0 still owns it.
    p.panic();
    while (mail.load() == Queued)
      tight_loop_contents();
    mail.store(Free);
    st.panic = state.load() == Stopping;
    int32_t tail[Frames]{};
    p.render(tail, Frames);
    for (int x : tail)
      st.tail += (x != 0);
    state.store(Idle);
  }
}
static void init() { multicore_launch_core1(render); }
static void report() {
  if (busy())
    return say("LIVE k=%u", progress.load());
  auto &s = take;
  auto &p = s.p;
  auto &b = p.bank;
  say("TOUR src=%u step=%u n=%u blocks=%u hash=%08x notes=%u late=%u "
      "lateTick=%u wrong=%u owners=%u peak=%u voices=%u drops=%u gap=%u "
      "clip=%u first=%u new=%u back=%u loads=%u hits=%u links=%u eject=%u "
      "reload=%u swaps=%u count=%u busy=%u refused=%u fail=%u cancel=%u err=%u "
      "max=%u render=%u prep=%u link=%u flip=%u over=%u misses=%u panic=%u "
      "tail=%u",
      source, step, voices, progress.load(), s.hash, s.attacks, s.late,
      st.firstLate, s.wrong, s.owners, s.peak, p.peak, p.drops, s.gap, s.clip,
      s.first, p.newSample, s.returned, b.loads, b.hits, b.links, b.evictions,
      st.evicted, b.swaps, st.lines, st.busy, st.firstBusy, st.fail, st.cancel,
      st.errors, st.maxUs, st.work, st.prep, st.link, st.boundary, st.over,
      st.late, st.panic, st.tail);
}
static bool handle(const char *cmd, unsigned opened) {
  unsigned n, v;
  if (!strcmp(cmd, "memory")) {
    unsigned used = uintptr_t(_sbrk(0)) - 0x20000000u;
    say("MEM used=%u stacks=8192 reserved=%u free=%u pool=%u stage=%u map=%u",
        used, used + 8192, 524288 - used, unsigned(sizeof(r35::arena)),
        unsigned(sizeof(Stage)), unsigned(sizeof(store::folder)));
  } else if (!strcmp(cmd, "reads"))
    store::status();
  else if (!strcmp(cmd, "suspend")) {
    store::r.active = 0;
    store::status();
  } else if (numbers(cmd, "read", n) && !busy() && store::begin(n, 1))
    say("OK read");
  else if (!strcmp(cmd, "map") && !busy() && !opened) {
    auto t = time_us_32();
    bool ok = store::prepare();
    say("MAP ok=%u us=%lu sectors=%lu", ok, time_us_32() - t,
        usb_bank::boot.sectors);
  } else if (!strcmp(cmd, "xip") && !busy() && !opened) {
    auto t = time_us_32();
    flash.ok = same(rom, pos[Objects + 2], expected);
    say("XIP ok=%u us=%lu", flash.ok, time_us_32() - t);
  } else if (!strcmp(cmd, "tour"))
    report();
  else if (numbers(cmd, "mark", n) && !busy() && n < st.lines) {
    auto &m = line[n];
    say("MARK k=%u id=%u read=%u fetch=%u io=%u verified=%u link=%u flip=%u "
        "elapsed=%u tick=%u eject=%u",
        m.k, m.id, m.disk, m.fetch, m.io, m.verified, m.link, m.commit,
        m.elapsed, m.active, m.evicted);
  } else if (numbers(cmd, "run", n, &v) && n <= 6 && v && v <= 6 && !busy()) {
    source = n ? (n - 1) % 2 + 1 : 0;
    step = n >= 5 ? 10 : n >= 3 ? 1 : 100;
    endTick = step == 1 ? 3000 : step == 10 ? 4200 : 16000;
    voices = v;
    if ((source == 1 && !flash.ok) || (source == 2 && !store::approved) ||
        (opened && (step != 100 || iso.start || iso.muted)))
      return say("REFUSED"), true;
    take.~Music();
    new (&take) tour::Music{};
    st = {};
    progress.store(0);
    take.p.bank.stage.serial =
        source == 1 ? flash.generation() : store::folder.generation();
    synced = opened;
    if (synced) {
      iso.wait = iso.frames + 8;
      iso.start = 2;
    }
    state.store(Playing);
    say("OK run=%u", n);
  } else
    return false;
  return true;
}
} // namespace show
