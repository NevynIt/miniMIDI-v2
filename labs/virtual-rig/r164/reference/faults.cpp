#include "player.hpp"
#include <cassert>
#include <cstdio>
using namespace mm164;
namespace {
Player p;
short block[2400];
int heard;
void advance() {
  assert(p.render(block, 1200));
  for (auto x : block)
    if (x)
      heard++;
}
void tap(unsigned key) {
  assert(p.panel(0, 1, 144, key, 127));
  assert(p.panel(0, 1, 128, key, 0));
}
struct Volume {
  Byte bytes[100000];
  unsigned n, epoch = 1;
  mm161::Source source() {
    return {this, n, epoch, [](void *ctx) -> uint32_t { return static_cast<Volume *>(ctx)->epoch; },
            [](void *ctx, uint32_t at, Byte *b, unsigned n) {
              memcpy(b, static_cast<Volume *>(ctx)->bytes + at, n);
              return true;
            }};
  }
} media;
Player sampler;
} // namespace
int main() {
  assert(p.good());
  p.enabled = true;
  Ticket keys{}, apc{}, panel{};
  assert(p.attach(Keys, keys) == Code::Ok && p.attach(AKeys, apc) == Code::Ok &&
         p.attach(APanel, panel) == Code::Ok);
  assert(p.receive(keys, 250, 0, 0) == Code::Ok && p.song.transport().playing);
  assert(p.receive(keys, 252, 0, 0) == Code::Ok && !p.song.transport().playing && p.systems == 2);
  assert(p.configure(1, 1, 1) == Status::ok);
  assert(p.play(1, 144, 64, 100));
  advance();
  assert(p.play(1, 144, 64, 113));
  advance();
  assert(p.play(1, 128, 64, 9));
  for (int i = 0; i < 5; i++)
    advance();
  assert(p.rack.demand().voices == 1 && heard);
  assert(p.play(1, 128, 64, 10));
  for (int i = 0; i < 5; i++)
    advance();
  assert(!p.rack.demand().voices);
  // A contact originating during unload must keep its FIFO place.
  assert(p.disable(1) == Status::ok);
  assert(p.play(1, 144, 61, 92) && p.activate(1) == Status::ok);
  assert(p.play(1, 144, 61, 83) && p.play(1, 128, 61, 0));
  for (int i = 0; i < 5; i++)
    advance();
  assert(p.rack.demand().voices == 1);
  assert(p.play(1, 128, 61, 0));
  assert(p.receive(keys, 144, 55, 80) == Code::Ok);
  assert(p.program(2, Sound::Brass, true) == Status::busy);
  assert(p.rack.applied(1) && !p.rack.applied(2));
  p.clearError();
  assert(p.receive(keys, 128, 55, 0) == Code::Ok);
  assert(p.program(2, Sound::Brass, true) == Status::ok && !p.rack.applied(1));
  assert(p.activate(1) == Status::ok);
  assert(p.configure(2, 6, 6) == Status::voices && p.settings.slot[1].minimum == 0);
  p.clearError();
  auto corrupt = p.settings.slot[1].patch;
  corrupt.version = 0;
  assert(p.activate(2, &corrupt) != Status::ok && p.rack.applied(2)->version == 1);
  p.clearError();
  tap(98);
  tap(live::coord(12));
  tap(live::coord(15));
  tap(live::coord(39));
  assert(p.rack.applied(16) && p.selection(0) == 16 && p.selection(1) == 1);
  tap(live::coord(38));
  tap(0);
  assert(!p.rack.applied(16) && p.a.panel.page == live::MIDI);
  assert(p.receive(apc, 176, 64, 127) == Code::Ok);
  assert(p.receive(apc, 144, 71, 100) == Code::Ok);
  advance();
  assert(p.detach(apc) == Code::Ok && p.detach(panel) == Code::Ok);
  for (int i = 0; i < 6; i++)
    advance();
  assert(!p.rack.demand().voices);
  // Stale input cannot operate the replacement.
  assert(p.receive(apc, 144, 71, 100) == Code::Stale);
  apc = {};
  panel = {};
  assert(p.attach(AKeys, apc) == Code::Ok && p.attach(APanel, panel) == Code::Ok);
  assert(p.receive(panel, 144, 98, 127) == Code::Ok);
  tap(81);
  assert(p.graph.muted());
  tap(91);
  assert(!p.graph.muted() && p.song.transport().playing);
  assert(p.receive(apc, 144, 62, 99) == Code::Ok);
  advance();
  p.panic();
  heard = 0;
  advance();
  assert(!heard);
  auto f = fopen("reference/Crossing.mmp", "rb");
  assert(f);
  media.n = fread(media.bytes, 1, sizeof media.bytes, f);
  fclose(f);
  assert(sampler.open(media.source()) && sampler.streams(3));
  assert(sampler.play(16, 144, 60, 95));
  sampler.enabled = true;
  assert(sampler.render(block, 1200));
  ++media.epoch;
  assert(!sampler.render(block, 1200) && !sampler.sample[1].ready() && sampler.error);
  sampler.clearError();
  assert(sampler.play(1, 144, 60, 95) && sampler.render(block, 1200));
  for (auto x : block)
    if (x)
      heard++;
  assert(heard);
  Byte shortSave[1024];
  assert(!sampler.save(mm161::Sink::bytes(shortSave, 1024), 3));
  assert(sampler.rack.applied(1));
  puts("System, steals, disabled FIFO, held single-mode refusal, guarantees, invalid patch, two "
       "banks, panel disconnect, Panic, stale media and short save passed");
}
