#pragma once
#include "reader.hpp"

namespace r134 {
// Each slot has a single owner at a time. Transfer an idle slot to the loader
// to call prepare(), then publish its pointer and Error through the host queue.
struct Slot {
  Slot() {} // Keep the large static player buffers out of the flash data image.
  Selection s{};
  samples::Player player{};
  bool ready = false;
  Error prepare(Reader &reader, IO io, const char *path, unsigned preset,
                uint32_t id, unsigned rolling = Rolling) {
    ready = false;
    auto e = reader.load(io, path, preset, id, s);
    if (e == Error::ok)
      e = prime(io, s, player, rolling);
    ready = e == Error::ok;
    return e;
  }
  bool resident(unsigned i) const {
    auto &z = player.index.zones[i];
    return player.cache.starts[i].limit >= (z.loop == 1 ? z.end : z.frames);
  }
  // A request owns the slot until the loader returns the page, even after
  // panic. Only the audio owner tests/completes a pending request.
  bool pending(uint32_t id, samples::Request q) const {
    auto &c = player.cache;
    return ready && id == s.generation && c.pending &&
           q.file == c.request.file && q.offset == c.request.offset &&
           q.size == c.request.size;
  }
  bool supply(uint32_t id, samples::Request q, const uint8_t *data) {
    return pending(id, q) && player.cache.supply(data, q.size);
  }
  // Call only after the loader returns a failed request and relinquishes
  // the slot. request() will choose the most urgent outstanding page anew.
  bool discard(uint32_t id, samples::Request q) {
    if (!pending(id, q))
      return false;
    player.cache.pending = nullptr;
    return true;
  }
};
// No I/O or allocation. Consume R12's native 64-frame blocks in 48-frame
// callbacks, retaining the exact samples and at most one partial block.
// current and tail belong exclusively to the audio owner.
struct Stage {
  Slot *current{}, *tail{};
  bool pedal{};
  int16_t l[samples::Block]{}, r[samples::Block]{};
  unsigned at = samples::Block;
  void panic() {
    for (auto p : {current, tail})
      if (p)
        p->player.silence();
    at = samples::Block;
    pedal = false;
  }
  bool activate(Slot &next, uint32_t requested) {
    if (!next.ready || next.s.generation != requested || tail ||
        &next == current)
      return false;
    tail = current;
    current = &next;
    current->player.sustain(pedal);
    return true;
  }
  Slot *retire() {
    if (!tail || tail->player.active() || tail->player.cache.pending)
      return nullptr;
    for (auto &k : tail->player.keys)
      if (k.down)
        return nullptr;
    auto old = tail;
    tail = nullptr;
    return old;
  }
  void note(unsigned key, unsigned velocity) {
    if (!velocity)
      off(key);
    else if (current)
      current->player.note(key, velocity);
  }
  void off(unsigned key) {
    if (key > 127)
      return;
    // A release of a key held across a change belongs to its old owner.
    if (tail && tail->player.keys[key].down)
      tail->player.off(key);
    else if (current)
      current->player.off(key);
  }
  void sustain(bool on) {
    pedal = on;
    for (auto p : {current, tail})
      if (p)
        p->player.sustain(on);
  }
  void render48(int16_t *left, int16_t *right) {
    for (unsigned i = 0; i < 48; ++i) {
      if (at == samples::Block) {
        at = 0;
        if (current)
          current->player.render(l, r);
        else {
          memset(l, 0, sizeof l);
          memset(r, 0, sizeof r);
        }
        if (tail && tail->player.active()) {
          int16_t a[samples::Block], b[samples::Block];
          tail->player.render(a, b);
          for (unsigned k = 0; k < samples::Block; ++k) {
            l[k] = std::clamp(int(l[k]) + a[k], -32768, 32767);
            r[k] = std::clamp(int(r[k]) + b[k], -32768, 32767);
          }
        }
      }
      left[i] = l[at];
      right[i] = r[at++];
    }
  }
};
} // namespace r134
