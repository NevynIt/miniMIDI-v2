// Fixed-width observation protocol for the native binary, WASM and local page.
// These buffers belong to the lab, not to the inter-board protocol.
#include "bridge.hpp"
#ifdef NATIVE
#include <cstdio>
#endif
using namespace unison;

struct Message {
  Input op;
  uint32_t pc, path, generation, serial, midi, due;
};
struct Request {
  uint32_t slot;
  Edit edit;
  uint32_t count;
  Message events[MaxPackets];
  AudioValue backing[Frames];
};
struct Response {
  uint32_t revision, path, gen1, gen2, gates, down, sustain, paused, attacks,
      releases, stale, copies;
  uint32_t gain, divisor, rejected, dropped, count, routed, notes1, notes2;
  Outcome results[MaxPackets];
  AudioValue dry[Frames], drive[Frames], usb[Frames], tdm[Frames], mix[Frames];
};
static_assert(sizeof(Request) == 91 * 4 && sizeof(Response) == 196 * 4);

static Request request;
static Response response;
static Engine engine;
static Bridge link(engine);

#ifdef __wasm__
#define API(name) __attribute__((export_name(#name)))
#else
#define API(name)
#endif
extern "C" {
API(inputs) Request *inputs() { return &request; }
API(step) Response *step() {
  if (request.count > MaxPackets)
    return nullptr;
  Error err = link.edit(request.edit);
  if (err != (request.edit == Edit::Reject ? Error::chain : Error::ok))
    return nullptr;
  if (link.begin(request.slot, request.backing) != Error::ok)
    return nullptr;
  for (unsigned i = 0; i < request.count; ++i) {
    auto m = request.events[i];
    if (m.pc < 1 || m.pc > 2 || m.path > 2)
      return nullptr;
    r48::Packet p{m.generation,          m.serial,
                  uint8_t(m.pc - 1),     r48::Path(m.path),
                  uint8_t(m.midi >> 16), uint8_t(m.midi >> 8),
                  uint8_t(m.midi)};
    if (link.send(m.op, p, m.due) != Error::ok)
      return nullptr;
  }
  if (link.render() != Error::ok)
    return nullptr;
  auto &o = response;
  const auto &r = link.owners();
  const auto &p = link.ports();
  o.revision = engine.stats().revision;
  o.path = r.ports[0].path;
  o.gen1 = r.ports[0].generation;
  o.gen2 = r.ports[1].generation;
  o.gates = link.gates();
  o.down = link.gates(true);
  o.sustain = !!r.ports[0].pedal + 2u * !!r.ports[1].pedal;
  o.paused = engine.muted();
  o.attacks = link.attacks;
  o.releases = link.releases;
  o.stale = link.stales;
  o.copies = link.duplicates;
  o.gain = engine.active().chains[p.fx].fx[0].parameter;
  o.divisor = engine.active().chains[p.bus[link.side()]].fx[0].parameter;
  o.rejected = engine.stats().rejected;
  o.dropped = engine.stats().dropped;
  o.count = link.count();
  o.routed = engine.block(p.guest[0]).count + engine.block(p.guest[1]).count;
  o.notes1 = o.notes2 = 0;
  for (const auto &v : r.voices)
    if (v.velocity && v.key >= 60 && v.key < 92)
      (v.source ? o.notes2 : o.notes1) |= 1u << (v.key - 60);
  for (unsigned i = 0; i < MaxPackets; ++i)
    o.results[i] = i < o.count ? link.outcome(i) : Outcome{};
  for (unsigned i = 0; i < Frames; ++i) {
    o.dry[i] = engine.original(p.fx).pcm[i];
    o.drive[i] = engine.block(p.fx).pcm[i];
    o.usb[i] = engine.block(p.bus[0]).pcm[i];
    o.tdm[i] = engine.block(p.bus[1]).pcm[i];
    o.mix[i] = engine.block(link.mainOut()).pcm[i];
  }
  return &o;
}
}
#ifdef NATIVE
int main() {
  while (std::fread(&request, sizeof(request), 1, stdin)) {
    if (!step() || std::fwrite(&response, sizeof(response), 1, stdout) != 1)
      return 1;
  }
  return std::ferror(stdin) ? 2 : 0;
}
#endif
