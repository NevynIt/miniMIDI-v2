#pragma once
#include "ff.h"
#include "r47/night.hpp"
#include "r76/deck.hpp"
#include "store.hpp"
#include <cstdio>
#include <new>

namespace set78 {
#include "pack.hpp"
constexpr const char *voices[] = {"Reed", "Halo", "Pocket", "Soft"};
constexpr const char *kits[] = {"Pocket", "Deep", "Low", "Loose", "Tight", "High", "Air", "Glass"};
constexpr unsigned rates[] = {100, 67, 75, 89, 106, 119, 133, 150};
constexpr unsigned endFrame = 737280;
using mini::Midi;
using r65::Result;
using r65::session;
using r65::Tone;

// After R65 validates the complete revision, read its *actual* selected
// folder. This is the only path into R76's sample bank and R47's SQC1.
inline bool fetch(const char *relative, unsigned char *dst, unsigned bytes) {
  char path[96];
  auto &s = session.source;
  std::snprintf(path, sizeof path, "Sets/%s/%c/%s", s.name, s.side(), relative);
  FIL f;
  if (f_open(&f, path, FA_READ) != FR_OK) return false;
  UINT got = 0;
  bool ok = f_size(&f) == bytes && f_read(&f, dst, bytes, &got) == FR_OK && got == bytes;
  return f_close(&f) == FR_OK && ok;
}

struct Band {
  mini::Sequencer song;
  mini::CueTrack cues;
  alignas(night::Deck) uint8_t space[sizeof(night::Deck)];
  night::Deck *owner = nullptr;
  r76::Deck deck;
  unsigned baseRows = 0, events = 0, launches = 0, launchAt = 0, scoreStart = 0, lastKit = 0;
  int queued = -1;
  mini::Id sceneId = 0;
  bool keysDown[128]{}, pedal = false, open[2][128]{}, tapePedal = false;
  unsigned gate[8]{}, fallback = 0;
  unsigned peak = 0, frames = 0, peakMeter = 0;
  bool broken = false;

  static void deliver(void *ctx, const mini::Output &o) {
    auto &b = *static_cast<Band *>(ctx);
    auto m = o.midi;
    const bool direct = o.port == mini::Port::Direct, take = !direct && o.track == night::target;
    const unsigned source = direct ? 1 : take ? 2 : 3;
    if (!direct && !take) ++b.events;
    auto &t = session.edit;
    bool pad = (m.status & 15) == 9;
    if (m.on()) {
      unsigned pc;
      if (direct || take) {
        pc = pad ? unsigned(r76::Pocket) : m.a < t.split ? t.low : t.high;
        // A Decent Sampler region outside 60..96 would be silent.
        if (pc == r76::Halo && (m.a < 60 || m.a > 96)) {
          pc = r76::Soft;
          ++b.fallback;
        }
        b.deck.choose(pc);
      }
      unsigned gain = t.gain[direct || take ? pad ? 2 : m.a < t.split ? 0 : 1 : 3];
      m.b = uint8_t((m.b * gain + 50) / 100);
      if (!m.b) return;
    }
    b.deck.send(m.status, m.a, m.b, source);
    if ((direct || take) && pad && m.on() && b.deck.down) {
      // Only a new Pocket voice is tuned. R46 accompaniment stays original.
      const unsigned id = b.deck.held[b.deck.down - 1].id;
      for (auto &v : b.deck.player.voices)
        if (v.z && v.id == id) v.step = (v.step * rates[t.kit] + 50) / 100;
      b.lastKit = t.kit;
    }
  }
  static void noticed(void *ctx, mini::Notice n) {
    auto &b = *static_cast<Band *>(ctx);
    if (!b.sceneId || b.sceneId != n.result.id || n.result.status == mini::Status::Queued) return;
    if (n.result.status == mini::Status::Applied) {
      ++b.launches;
      b.launchAt = unsigned(n.frame) - b.scoreStart;
    }
    b.queued = -1;
    b.sceneId = 0;
  }
  bool apply(const Tone &t) {
    auto s = owner->read().settings;
    s.start = mini::RecordStart(t.first);
    constexpr mini::Ports sources[] = {night::musical, 1, 2, 4};
    s.monitor = sources[t.monitor];
    s.record = sources[t.record];
    auto old = owner->read().settings;
    if ((s.start != old.start || s.monitor != old.monitor || s.record != old.record) &&
        !owner->configure(s))
      return false;
    deck.send(r76::Ember, t.ember);
    return true;
  }
  unsigned takeRows() const { return song.rows() - baseRows; }
  // The R47 take is literal MIDI on T4. Keep event order and integer ticks.
  bool capture() {
    if (takeRows() > 56 || song.stats().overflow) return false;
    Tone t = session.edit;
    t.count = 0;
    memset(t.take, 0, sizeof t.take);
    for (int i = 0; i < song.rows(); ++i) {
      mini::Row row;
      if (!song.row(i, row)) return false;
      if (row.target.track != int(night::target)) continue;
      if (t.count >= 56 || row.event.gate) return false;
      auto *p = t.take[t.count++];
      for (unsigned j = 0; j < 4; ++j)
        p[j] = uint8_t(row.event.at >> (8 * j));
      auto m = row.event.midi;
      p[4] = m.status;
      p[5] = m.a;
      p[6] = m.b;
      p[7] = m.source;
    }
    return r65::edit(t) == Result::Ok;
  }
  void forget() {
    memset(keysDown, 0, sizeof keysDown);
    memset(gate, 0, sizeof gate);
    memset(open, 0, sizeof open);
    pedal = tapePedal = false;
  }
  bool load() {
    if (owner) {
      owner->~Performance();
      owner = nullptr;
    }
    broken = true;
    deck.reset();
    forget();
    events = launches = launchAt = peak = peakMeter = frames = fallback = sceneId = 0;
    queued = -1;
    if (!fetch("song.sqc", night8, sizeof night8) || !night::load(song, cues) ||
        !fetch("set.mmi", r76::mmi, sizeof r76::mmi))
      return false;
    for (unsigned i = 0; i < 12; ++i)
      if (!fetch(files[i], r76::originals + r76::offsets[i], r76::offsets[i + 1] - r76::offsets[i]))
        return false;
    if (!deck.mount(r76::Mounted)) return false;
    mini::Scene full;
    for (auto &slot : full.slots)
      slot = mini::keep;
    full.slots[1] = 0;
    if (!song.scene(0, full)) return false;
    baseRows = song.rows();
    auto &t = session.edit;
    for (unsigned i = 0; i < t.count; ++i) {
      const auto *p = t.take[i];
      uint32_t at = 0;
      for (unsigned j = 0; j < 4; ++j)
        at |= uint32_t(p[j]) << (8 * j);
      if (at >= 8 * mini::bar || (p[7] != 1 && p[7] != 2) ||
          !song.add({night::target, 0}, {at, 0, {p[4], p[5], p[6], p[7]}}))
        return false;
    }
    owner = new (space) night::Deck(song, night::musical, {this, deliver, noticed});
    broken = !apply(t);
    return !broken;
  }
  bool live() const {
    for (bool k : keysDown)
      if (k) return true;
    return pedal;
  }
  bool recording() const { return song.transport().recorder >= 0; }
  bool armed() const { return owner->read().armed.track >= 0; }
  void midi(Midi m) {
    bool stopped = !song.transport().playing;
    auto ok = owner->input(m);
    if (stopped && song.transport().playing) scoreStart = unsigned(song.transport().frame);
    if (!ok || !recording() || !(owner->read().settings.record & mini::portBit(m.source))) return;
    if (m.on() || m.off()) open[m.source - 1][m.a] = m.on();
    if (m.status == 176 && m.a == 64) tapePedal = m.b >= 64;
    session.dirty = true;
  }
  // Seal a partial overdub without cutting the live monitor under the player's hand.
  void seal() {
    if (!recording()) return;
    for (unsigned c = 0; c < 2; ++c)
      for (unsigned i = 0; i < 128; ++i)
        if (open[c][i]) {
          song.input(mini::Input::Record, {uint8_t(c ? 137 : 128), uint8_t(i), 0, uint8_t(c + 1)});
          open[c][i] = false;
        }
    if (tapePedal) song.input(mini::Input::Record, {176, 64, 0, 1});
    tapePedal = false;
  }
  void key(unsigned n, unsigned v) {
    if (keysDown[n] == bool(v)) return;
    keysDown[n] = bool(v);
    midi({uint8_t(v ? 144 : 128), uint8_t(n), uint8_t(v), 1});
  }
  void sustain(bool on) {
    if (on == pedal) return;
    pedal = on;
    midi({176, 64, uint8_t(on ? 127 : 0), 1});
  }
  void endHit(unsigned i) {
    if (gate[i]) midi({137, uint8_t(keys[i]), 0, 2});
    gate[i] = 0;
  }
  void strike(unsigned i, unsigned velocity) {
    endHit(i);
    midi({153, uint8_t(keys[i]), uint8_t(velocity), 2});
    gate[i] = 301; // 400 ms. The longest unshifted hit is 390 ms.
  }
  void release() {
    for (unsigned i = 0; i < 128; ++i)
      key(i, 0);
    sustain(false);
    for (unsigned i = 0; i < 8; ++i)
      endHit(i);
  }
  void play() {
    if (song.transport().playing) {
      if (recording()) {
        seal();
        song.endTake();
      }
      song.pause();
      return;
    }
    if (!song.transport().paused) scoreStart = unsigned(song.transport().frame);
    owner->play();
  }
  void stop(bool panic = false) {
    seal();
    if (panic) {
      owner->panic();
      deck.panic();
      forget();
    } else {
      owner->stop();
      // Stop ends the Take pedal only, not the live player's pedal.
      deck.send(176, 64, 0, 2);
    }
    sceneId = 0;
    queued = -1;
    if (song.head(1).slot != 0) song.request({mini::Op::Launch, {1, 0}});
  }
  bool scene(int which) {
    if (!song.transport().playing) return false;
    if (sceneId) song.cancel(sceneId);
    if (which < 0) return true;
    auto r = owner->scene(which);
    if (!r) return false;
    queued = which;
    sceneId = r.id;
    return true;
  }
  void block(int16_t *dst) {
    if (broken) {
      memset(dst, 0, 256);
      return;
    }
    for (unsigned i = 0; i < 8; ++i) {
      if (gate[i] == 1)
        endHit(i);
      else if (gate[i])
        --gate[i];
    }
    song.advance(64);
    deck.tick();
    for (unsigned i = 0; i < 64; ++i) {
      int l = deck.player.left[i] * session.edit.level / 100;
      int r = deck.player.right[i] * session.edit.level / 100;
      *dst++ = int16_t(l);
      *dst++ = int16_t(r);
      peakMeter = std::max(peakMeter, unsigned(std::max(std::abs(l), std::abs(r))));
    }
    frames += 64;
    peak = std::max(peak, peakMeter);
    // Exact half-open eight-bar performance. Continue for another pass if taking.
    if (song.transport().playing && song.transport().position >= 8 * mini::bar && !recording() &&
        !takeRows())
      stop();
  }
};
} // namespace set78
