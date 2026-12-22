#pragma once
#include "ports.hpp"
namespace r163 {
// R146 has 128-frame DMA rings. Graph blocks may stop on any event boundary.
// Each FIFO is single owner. Empty output is cleared, never repeat a past half.
struct Fifo {
  int16_t pcm[256]{};
  unsigned rd{}, wr{};
  void clear() { rd = wr = 0; }
  bool put(const int16_t *in, unsigned n) {
    if (n > 128 - (wr - rd))
      return false;
    for (unsigned j = 0; j < n; ++j) {
      auto p = (wr++ & 127) * 2;
      pcm[p] = *in++;
      pcm[p + 1] = *in++;
    }
    return true;
  }
  bool get(int16_t *out, unsigned n) {
    if (n > wr - rd)
      return false;
    for (unsigned j = 0; j < n; ++j) {
      auto p = (rd++ & 127) * 2;
      *out++ = pcm[p];
      *out++ = pcm[p + 1];
    }
    return true;
  }
};
struct Peer {
  Graph &graph;
  Plan &plan;
  Ticket port[4]{};
  Fifo lane[4]{};
  unsigned gaps{};
  static constexpr Key base = 0x16310;
  Code claim() {
    if (plan.id != PiZero)
      return Code::Unsupported;
    return plan.reserve(LinkBus);
  }
  Code connect(Frame now) {
    if (!plan.used[LinkBus].pins || port[0].generation)
      return Code::Conflict;
    for (unsigned i = 0; i < 4; i++) {
      IO io{};
      io.user = lane + i;
      io.reset = [](void *p) { static_cast<Fifo *>(p)->clear(); };
      if (i % 2)
        io.pull = [](void *p, Frame, unsigned n, int16_t *d) {
          return static_cast<Fifo *>(p)->get(d, n);
        };
      else
        io.push = [](void *p, Frame, unsigned n, const int16_t *d) {
          return static_cast<Fifo *>(p)->put(d, n);
        };
      auto r = graph.attach({base + i, Byte(i % 2 ? Capture : Playback),
                             Path::Board, base + i / 2},
                            io, port[i]);
      if (r != Code::Ok) {
        disconnect(now);
        return r;
      }
    }
    return Code::Ok;
  }
  void disconnect(Frame now) {
    for (auto &t : port)
      if (t.generation) {
        auto r = graph.detach(t, now);
        if (r != Code::Stale && r != Code::Busy)
          t = {};
      }
    for (auto &q : lane)
      q.clear();
    plan.release(LinkBus);
  }
  void service(unsigned index, volatile uint32_t *words, bool codec, bool rx) {
    int16_t samples[128]{};
    auto &q = lane[index];
    if (!rx && !q.get(samples, 64))
      ++gaps;
    for (unsigned j = 0; j < 64; j++) {
      auto *p = samples + j * 2;
      if (codec) {
        for (int k = 0; k < 2; k++) {
          if (rx)
            p[k] = int16_t(words[j * 2 + k] >> 15);
          else
            words[j * 2 + k] = uint32_t(uint16_t(p[k])) << 15;
        }
      } else if (rx) {
        auto pair = words[j * 8 + 1];
        p[0] = int16_t(pair >> 16);
        p[1] = int16_t(pair);
      } else
        words[j * 8 + 1] = (uint32_t(uint16_t(p[0])) << 16) | uint16_t(p[1]);
    }
    if (rx && !q.put(samples, 64)) {
      q.clear();
      q.put(samples, 64);
      ++gaps;
    }
  }
};
#if R163_BOARD == 0 && !defined(R163_NO_LINK)
Code startLink(Peer &, bool lead);
void stopLink(Peer &, Frame);
void pollLink(Peer &, Frame);
#endif
} // namespace r163
