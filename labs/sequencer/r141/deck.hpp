#pragma once
#include "stream.hpp"
#include <optional>

namespace reel {
struct Report {
  Stats io{};
  unsigned voices = 0, rows = 0, attacks = 0, clips = 0, peak = 0, seam = 0;
};

// One foreground owner. Media are a caller-supplied simulation. Each slot
// keeps its own leading pages so a fresh take can turn immediately while
// the last write drains. Keep the parent untouched until after verification.
struct Deck {
  Band band;
  Bank bank[3]{};
  unsigned kept = 0, serial = 0;
  bool split;
  Report result{};
  // No FIFO or wire ring on the call stack. One persistent workspace.
  std::optional<Stream> worker;
  LinkBuffer link{};
  Page page{};
  Deck(Media (&files)[3], bool two) : split(two) {
    for (int i = 0; i < 3; i++) {
      bank[i].media = &files[i];
      bank[i].role = two && i == 1 ? r120::Role::C : r120::Role::B;
    }
  }
  void stop() {
    band.clock.stop();
    band.rack.emplace<0>();
    band.n = 0;
    // Retire already committed releases against the now-closed sink.
    // The test score's longest gate is 21000 frames.
    if (band.layer) {
      assert(band.clock.clear({0, 0}));
    }
    auto offset = band.clock.transport().frame % frames;
    if (offset || band.clock.scheduled()) {
      band.clock.advance(frames - offset);
    }
    if (band.layer) {
      band.layer = band.n = 0;
    }
    assert(!band.clock.rows() && !band.clock.scheduled() && !band.clock.voices());
  }

  // A record cycle consists of one turn live followed immediately by
  // one turn of the new tape alone. Play and undo read the selected tape.
  // Sink is instrumentation. It never supplies samples to the deck.
  template <class Sink> bool cycle(int command, int feedback, Config config, Sink &sink) {
    if (command < -1 || command > 1 || (command == 1 && kept == 3) || (command == 0 && !kept) ||
        (command == -1 && kept < 2) || feedback < 0 || feedback > 10000)
      return false;
    bool record = command == 1;
    unsigned target = kept + command;
    Bank *source = command == -1 ? &bank[target - 1] : kept ? &bank[kept - 1] : nullptr;
    Bank *next = record ? &bank[kept] : nullptr;
    result = {};
    band.clock.play();
    if (record) {
      next->generation = ++serial;
      band.install(target);
      result.rows = band.clock.rows();
    }
    assert(band.clock.transport().position % (2 * mini::bar) == 0);
    config.split = split;
    auto &s = worker.emplace(config);
    s.select(source);
    s.dst = next;
    auto first = unsigned(band.clock.transport().frame / block) + r120::Hop;
    const unsigned count = record ? 2 * blocks : blocks;
    for (unsigned i = 0; i < r120::Hop; i++)
      link.stage(s, i, first + i);
    Frame last{};
    for (unsigned i = 0; i < count && !s.stats.error; i++) {
      const bool printing = record && i < blocks;
      unsigned k = first + i;
      sink.start();
      if (config.interrupt && i == 1717) {
        s.fail(Interrupted);
        break;
      }
      r120::Stereo old;
      if (!link.take(k, source ? source->role : r120::Role::B, config.late && i == 1217, old)) {
        s.fail(Link);
        break;
      }
      unsigned ahead = i + r120::Hop;
      if (ahead == blocks && record) s.select(next);
      if (ahead < count) link.stage(s, ahead % blocks, k + r120::Hop, config.late && ahead == 1217);
      if (s.stats.error) break;
      Frame dry[block]{};
      band.render(dry);
      r120::Stereo mix;
      for (unsigned j = 0; j < block; j++) {
        Frame prior{old.pcm[2 * j], old.pcm[2 * j + 1]};
        int gain = printing ? feedback : 10000;
        Frame out = tape::record(dry[j], prior, gain);
        int l = dry[j].l + prior.l * gain / 10000, r = dry[j].r + prior.r * gain / 10000;
        result.clips += (l != out.l) + (r != out.r);
        result.peak = std::max({result.peak, unsigned(std::abs(l)), unsigned(std::abs(r))});
        if (i == blocks && !j)
          result.seam = std::max(std::abs(out.l - last.l), std::abs(out.r - last.r));
        last = out;
        mix.pcm[2 * j] = out.l;
        mix.pcm[2 * j + 1] = out.r;
      }
      if (printing) link.send(k, mix, page.audio.samples + (i % 10) * block);
      s.advance(Time(i + 1) * 1000);
      if (printing && i % 10 == 9) s.enqueue(page, i / 10);
      sink.end(printing);
      sink.collect(i, printing, dry, mix);
      if (record && i + 1 == blocks) {
        result.voices = band.peak;
        result.attacks = band.attacks;
        band.unload();
        source = next;
      }
    }
    if (band.layer) {
      result.voices = band.peak;
      result.attacks = band.attacks;
    }
    result.io = s.stats;
    if (s.stats.error) {
      stop();
      return false;
    }
    assert(!s.write.count && !s.read.count && (!record || (s.synced && s.flushed == pages)));
    assert(band.clock.transport().position % (2 * mini::bar) == 0);
    kept = target;
    return true;
  }
};
} // namespace reel
