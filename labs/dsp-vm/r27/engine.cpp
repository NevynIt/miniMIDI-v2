#include "engine.hpp"
#include <cstdlib>
#include <utility>

namespace undertow {
namespace {
// Assemble off the render path. Each take gets new VM registers and room history.
std::shared_ptr<const dsp::Program> prepare() {
  static auto image = [] {
    auto result = dsp::assemble(program);
    if (!result)
      std::abort();
    return std::make_shared<const dsp::Program>(std::move(result.program));
  }();
  return image;
}
} // namespace
Machine::Machine(Score score, bool smooth) : filter(prepare(), Rate), smooth(smooth) {
  if (score == Straight)
    events = straight;
  else if (score == Jump)
    events = jump;
  else
    events = takeover;
}

void Machine::publish(Row &r, unsigned frame, sweep::Values lanes) {
  const auto pcm = source.next(frame);
  r.drum = pcm.drum;
  r.bass = pcm.bass;
  r.bell = pcm.bell;
  bool drumHit = drum.tick(pcm.drum), bassHit = bass.tick(pcm.bass);
  r.drumEnv = drum.level;
  r.bassEnv = bass.level;
  taps.publish(frame, {{0, r.drumEnv, r.bassEnv, r.bell}});
  r.filterIn = taps.read(patch.filter);
  r.sendIn = taps.read(patch.send);
  r.tremoloIn = taps.read(patch.tremolo);
  r.triggerIn = taps.now.values[patch.trigger];
  r.edge = patch.trigger == Drum ? drumHit : patch.trigger == Bass && bassHit;
  auto hit = arp.tick(frame, frame < EndMusic ? patch.root : 0, r.edge);
  r.on = hit.on;
  r.off = hit.off;
  r.note = arp.current;
  r.colour = lanes.colour;
  r.feedback = lanes.feedback;
  r.pan = lanes.pan;
  r.glass = voice.tick(hit, arp.current != 0, r.colour);
}

void Machine::mix(Row &r) {
  // Bass controls how much of Glass enters the room. A cable change never clears it.
  r.send = amount(patch.send, r.sendIn);
  r.roomIn = scale(r.filtered, r.send);
  const auto wet = room.tick(r.roomIn);
  r.wetL = wet.left;
  r.wetR = wet.right;
  r.echo = echo.tick(r.filtered / 2, r.feedback);
  const int backing = int(r.drum) * 2 / 9 + int(r.bass) / 5;
  const int dry = int(r.filtered) + int(r.echo) / 2;
  const int l = backing + dry * (10000 - r.pan) / 20000 + r.wetL;
  const int h = backing + dry * (10000 + r.pan) / 20000 + r.wetR;
  r.left = saturate(l);
  r.right = saturate(h);
  clips += (r.left != l) + (r.right != h);
}

bool Machine::process(std::span<Row> rows) {
  const auto count = unsigned(rows.size());
  if (!patch.valid() || rows.empty() || rows.size() > MaxPull || cursor > End - count)
    return false;
  std::fill(rows.begin(), rows.end(), Row{});
  filter.begin(count);
  if (filter.trace().fault != dsp::Fault::None)
    return false;
  auto *glass = filter.buffer(dsp::Input).data;
  auto *cutoff = filter.buffer(dsp::Input + 1).data;
  auto *gain = filter.buffer(dsp::Input + 2).data;
  // R05 writes are independent of every modulation clock. Preserve same-frame ties.
  while (!events.empty() && events.front().frame < cursor + count) {
    auto w = events.front();
    if (inbox.push(w, cursor) != sweep::Inbox::accepted)
      return false;
    Row &r = rows[w.frame - cursor];
    ++r.writes;
    r.lastOrder = w.order;
    events = events.subspan(1);
  }
  auto produce = [&](unsigned i, sweep::Values lanes) {
    auto &r = rows[i];
    publish(r, cursor + i, lanes);
    glass[i] = r.glass;
    cutoff[i] = 1320 + amount(patch.filter, r.filterIn) * 3 / 4;
    gain[i] = amplitude(patch.tremolo, r.tremoloIn);
  };
  auto missed = smooth ? sweep::render(inbox, glide, cursor, count, produce)
                       : sweep::render(inbox, hold, cursor, count, produce);
  if (missed || !filter.run())
    return false;
  auto *out = filter.buffer(dsp::Output).data;
  auto *cutRead = filter.buffer(dsp::Output + 1).data;
  auto *ampRead = filter.buffer(dsp::Output + 2).data;
  for (unsigned i = 0; i < count; ++i) {
    Row &r = rows[i];
    r.filtered = out[i];
    r.cutoff = cutRead[i];
    r.gain = ampRead[i];
    mix(r);
  }
  cursor += count;
  return true;
}
} // namespace undertow
