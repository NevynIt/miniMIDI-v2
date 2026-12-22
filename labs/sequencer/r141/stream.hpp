#pragma once
#include "band.hpp"
#include "r120/wire.hpp"
#include "times.hpp"
#include <iterator>

namespace reel {
#ifdef REEL_DEEP
constexpr unsigned front = 32, capacity = 32;
#else
constexpr unsigned front = 8, capacity = 16;
#endif
using Page = tape::Page;
using Time = int64_t;
struct Media {
  Page file[pages];
}; // virtual media, outside the board RAM budget
struct Bank {
  Media *media;
  unsigned generation;
  r120::Role role;
  Page start[front]; // cached beginning while the other end finishes syncing
  bool valid(unsigned page, const Page &p) const {
    return p.check(pages, generation * pages + page) == tape::Check::OK;
  }
};
enum Failure { OK, Starved, Full, Link, Invalid, Sync, Interrupted };
struct Config {
  bool split = false;
  int ppm = 0; // storage service speed. Neither board advances the music clock.
  unsigned stall = 0, depth = capacity;
  bool late = false, corrupt = false, badSync = false, interrupt = false;
};
struct Stats {
  unsigned low = capacity, high = 0, reads = 0, writes = 0, drain = 0, misses = 0, first = 0;
  Failure error = OK;
};
struct Queue {
  Page buf[capacity];
  unsigned begin = 0, count = 0;
  Page &at(unsigned i) { return buf[(begin + i) % capacity]; }
  void pop(unsigned n) {
    assert(count >= n);
    begin = (begin + n) % capacity;
    count -= n;
  }
  void push(const Page &p) {
    assert(count < capacity);
    at(count++) = p;
  }
};

// Offline event simulation. A page becomes visible only at I/O completion.
// On one board both operations serialize. On two boards only a single
// reader and a single writer run at once, each on a distinct board.
struct Stream {
  Config cfg;
  Stats stats{};
  Queue read{}, write{};
  Bank *src = nullptr, *dst = nullptr;
  unsigned fetch = front, flushed = 0;
  Time now = 0;
  bool synced = false;
  enum Op { Idle, Read, Write, Flush };
  struct Job {
    Op op = Idle;
    Time until = 0;
  } job[2];
  explicit Stream(Config c) : cfg(c) { assert(c.depth >= 4 && c.depth <= capacity); }
  void fail(Failure code) {
    if (stats.error == OK) {
      stats.error = code;
      stats.first = unsigned(now / 1000);
    }
    stats.misses++;
  }
  void issue(unsigned i) {
    auto &j = job[i];
    bool mayRead = i == 0 && src && (src != dst || synced) && fetch < pages && read.count < cfg.depth;
    bool mayWrite = i == unsigned(cfg.split) && dst;
    unsigned cost = 0;
    if (mayWrite && flushed == pages && !synced) {
      j.op = Flush;
      cost = syncUs;
    } else if (mayRead && (!mayWrite || write.count < 4 || read.count < 5 ||
                           read.count + write.count < cfg.depth)) {
      j.op = Read;
      cost = readUs[stats.reads++ % std::size(readUs)];
    } else if (mayWrite && write.count >= 4) {
      j.op = Write;
      cost = writeUs[stats.writes++ % std::size(writeUs)];
      if (flushed == 160) cost += cfg.stall;
    } else
      return;
    j.until = now + (Time(cost) * 1000000 + 999999 + cfg.ppm) / (1000000 + cfg.ppm);
  }
  void complete(Job &j) {
    if (j.op == Read) {
      auto &p = src->media->file[fetch];
      if (!src->valid(fetch, p))
        fail(Invalid);
      else
        read.push(p);
      fetch++;
    } else if (j.op == Write) {
      for (int k = 0; k < 4; k++) {
        auto &p = dst->media->file[flushed];
        p = write.at(k);
        if (cfg.corrupt && flushed == 171) p.audio.samples[31].r ^= 1;
        if (!dst->valid(flushed, p)) fail(Invalid);
        ++flushed;
      }
      write.pop(4);
    } else {
      if (cfg.badSync)
        fail(Sync);
      else
        synced = true;
      stats.drain = unsigned(now - blocks * 1000);
    }
    j.op = Idle;
  }
  void advance(Time target) {
    assert(target >= now);
    while (!stats.error) {
      Job *next = nullptr;
      for (unsigned i = 0; i <= unsigned(cfg.split); i++) {
        auto &j = job[i];
        if (j.op == Idle) issue(i);
        if (j.op != Idle && j.until <= target && (!next || j.until < next->until)) next = &j;
      }
      if (!next) break;
      now = next->until;
      complete(*next);
    }
    now = target;
  }
  void select(Bank *p) {
    assert(!read.count && job[0].op != Read);
    src = p;
    fetch = front;
  }
  void enqueue(Page &p, unsigned i) {
    if (write.count >= cfg.depth) {
      fail(Full);
      return;
    }
    p.seal(pages, dst->generation * pages + i);
    if (i < front) dst->start[i] = p;
    write.push(p);
    stats.high = std::max(stats.high, write.count);
  }
  void next(unsigned i, tape::Audio &out) {
    if (!src) {
      out = {};
      return;
    }
    if (i >= front) {
      stats.low = std::min(stats.low, read.count);
      if (!read.count) {
        fail(Starved);
        return;
      }
    }
    auto &p = i < front ? src->start[i] : read.at(0);
    if (!src->valid(i, p)) {
      fail(Invalid);
      return;
    }
    out = p.audio;
    if (i >= front) read.pop(1);
  }
};

// The worker publishes the scheduled tape frame three blocks early.
// Alpha sends the actual mixed result at its play frame. A missing packet
// cannot be substituted with the previous block or slide the timeline.
struct LinkBuffer {
  r120::Wire future[r120::Hop]{};
  tape::Audio window{};
  static r120::Peer peer(r120::Role r) { return {r, 141, 1, 1, 1}; }
  void stage(Stream &s, unsigned index, unsigned k, bool late = false) {
    if (index % 10 == 0) s.next(index / 10, window);
    if (s.stats.error) return;
    auto &w = future[k % r120::Hop];
    if (late) {
      // Repeat the last published packet, including its original block number.
      w = future[(k - 1) % r120::Hop];
      return;
    }
    w.begin(peer(s.src ? s.src->role : r120::Role::B), k);
    r120::Stereo a;
    for (unsigned i = 0; i < block; i++) {
      auto x = window.samples[index % 10 * block + i];
      a.pcm[2 * i] = x.l;
      a.pcm[2 * i + 1] = x.r;
    }
    assert(w.origin() == k - r120::Hop && w.put(r120::Main, a));
    w.seal();
  }
  bool take(unsigned k, r120::Role role, bool late, r120::Stereo &old) {
    r120::Input in(&future[k % r120::Hop], peer(role), k);
    if (late) assert(in.result == r120::Result::Number);
    return in.read(r120::Main, old);
  }
  void send(unsigned k, const r120::Stereo &sum, Frame *dest) {
    r120::Wire w;
    auto a = peer(r120::Role::A);
    w.begin(a, k);
    assert(w.put(r120::Send, sum));
    w.seal();
    r120::Stereo capture;
    assert(r120::Input(&w, a, k).read(r120::Send, capture));
    for (unsigned i = 0; i < block; i++)
      dest[i] = {capture.pcm[2 * i], capture.pcm[2 * i + 1]};
  }
};
} // namespace reel
