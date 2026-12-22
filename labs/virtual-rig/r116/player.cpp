// Adapted from APC Live R101 wasm.cpp. One module per player. There is no
// USB driver, device I/O, audio backend or service interface in this build.
#include "r101/player.hpp"
#include "console.hpp"
#include "mix.hpp"
#include "workers.hpp"
#include <emscripten.h>

namespace {
using r96::Byte;
using r96::Origin;
struct Local {
  bool device() { return true; }
  bool pio() { return true; } // enable the extra memory-backed keyboard
} bus;
r96::Host<Local> host(bus);
r101::Digital digital;
r97::Speaker<r101::Digital> sink(digital);
r101::Ingress<r101::Digital> ingress{sink};
r101::Player<r101::Digital> player(sink);
auto &p = player.p;
auto &m = p.m;
bool remote;
unsigned k, peak, wetPeak;
int16_t output[96 * 64];

// R117 approval and R119 effect with R120's three-block return delay.
// Only the transport and budget inputs here are synthetic.
r117::Boots boots{{301, 0, 0, 0}};
r117::Rack rack(boots);
r119::Charlie echo;
struct Slot {
  r120::Stereo dry, wet;
  unsigned revision;
} ring[r120::Hop];
void flush() {
  for (auto &slot : ring)
    slot = {};
  echo.reset();
}

void mix(int16_t *out) {
  const auto &s = rack.read();
  auto &slot = ring[k % r120::Hop];
  r117::Stem ret{slot.revision ? slot.wet.pcm : nullptr,
                 r117::C,
                 boots.id[2],
                 slot.revision,
                 1,
                 k,
                 k - r120::Hop,
                 1};
  r120::Stereo print{}, unused{};
  r117::mix48(rack, {1, k, 1}, slot.dry.pcm, {}, ret, {}, out, print.pcm,
              unused.pcm);
  if (r117::accept(s, {1, k, 1}, ret, r117::C))
    for (auto v : slot.wet.pcm)
      wetPeak = std::max(wetPeak, unsigned(std::abs(int(v))));

  slot.revision = 0;
  player.render(slot.dry.pcm);
  if (s.eligible & r117::C) {
    r120::Work task{k, k + r120::Hop, {}, {}, true, false};
    for (unsigned i = 0; i < 96; i++)
      task.send.pcm[i] = r117::gain(slot.dry.pcm[i], s.live.send);
    if (echo.process48(task, slot.wet))
      slot.revision = s.revision;
  }
}

r118::Console controls(m, rack, true);
// R118 uses one revision for all instruments and clips. Read copies only
// to detect outside edits. Page, clock, selection and pedal are excluded.
live::Song previous;
void sample() {
  const auto &s = m.song;
  if (s.kit != previous.kit ||
      memcmp(s.strip, previous.strip, sizeof s.strip) ||
      memcmp(s.clip, previous.clip, sizeof s.clip) ||
      memcmp(&s.drums, &previous.drums, sizeof s.drums)) {
    controls.changed();
    previous = s;
  }
}
int gates(unsigned port) {
  int n = 0;
  for (const auto &v : m.voice)
    n += (v.down || v.held) && r100::Sessions::belongs(port, v.src);
  return n;
}
} // namespace

#define API extern "C" EMSCRIPTEN_KEEPALIVE
API void init(int simulation) {
  player.init();
  remote = simulation;
  host.observe = [](const r96::Event &e) { return ingress.observe(e); };
  host.disconnected = [](Origin o) { ingress.disconnect(o); };
  host.begin(remote);
  host.pc();
  if (remote) {
    boots.id[2] = 517;
    rack.observe(boots);
    host.mount(0, 0x09e8, 0x004e, 2, 2);
    // Session preset. PC and physical keys can hold the same Reed separately.
    // No browser navigation, release, edit or rejoin will change this route.
    m.song.midi.wet[3] = 4;
    m.wire();
  }
  p.setPage(live::Device);
  previous = m.song;
  controls.session(host.session(Origin::Pc));
}

API unsigned session() { return host.session(Origin::Pc); }
API void retire() {
  controls.session(0);
  host.detach(session());
  player.drain(host);
}
API unsigned join() {
  if (!host.online(Origin::Pc))
    host.pc();
  controls.session(session());
  return session();
}
API int edge(unsigned source, unsigned status, unsigned n, unsigned v) {
  if (source > 2 || status > 255 || n > 127 || v > 127)
    return 0;
  // The simulator mirrors one existing panel. The remote browser keybed
  // alone has a different lease (PC). The local player uses PC 1/2.
  auto origin =
      (source == 2 || (remote && source == 1)) ? Origin::Apc : Origin::Pc;
  unsigned cable = source == 1 ? 1 : source == 2 || remote ? 0 : 2;
  Byte cin = Byte((cable << 4) | (status >> 4));
  bool accepted = host.receive(host.session(origin),
                               {cin, Byte(status), Byte(n), Byte(v)}, k * 1000);
  player.drain(host);
  if (m.panic) {
    flush();
    rack.panic();
  } else if (rack.muted())
    rack.resume();
  if (source == 1 && n == 81 && status == 144 && v)
    flush();
  sample();
  // Even a blocked press reached ingress. Its release must reach the latch.
  return accepted;
}
API int lamp(int i) {
  if (unsigned(i) >= 55)
    return 0;
  auto a = live::panelPacket(i, p.lamp(i));
  return a[1] << 16 | a[2] << 8 | a[3];
}
// Receive one bounded musical line at the boundary. The fixture has no
// maintenance interpreter. Reject even valid operations outside this page.
API const char *post(const char *text) {
  using namespace r117;
  static r118::Reply reply;
  r118::Command cmd{};
  const auto n = strnlen(text, 73);
  if (!n || n > 72 || text[n - 1] != '\n' || !r118::decode(text, n - 1, cmd) ||
      !strchr("HIGTRF", cmd.op))
    return "";
  Fit fit{};
  for (auto &cost : fit.board)
    cost = {200000, 400000, 800, 1000, 1, 1};
  const auto last = rack.read().request;
  const auto code = controls.handle(cmd, reply, remote ? &fit : nullptr);
  if (cmd.op == 'T' && code == Code::applied)
    previous = m.song;
  if (cmd.op == 'F' && code == Code::waiting && last != rack.read().request) {
    for (auto who : {A, C})
      if (rack.read().need & who)
        rack.ack(who,
                 respond(controls.cue(), who, boots.id[index(who)], Code::ok),
                 k);
  }
  return reply.line;
}
API const char *description() { return p.msg; }
API unsigned state(unsigned index) {
  const auto &s = rack.read();
  const int vals[] = {p.page,
                      p.t,
                      p.bank,
                      m.seq.transport().playing,
                      m.panic,
                      player.showing,
                      int(m.frames),
                      int(m.attacks.hits[1]),
                      m.song.master,
                      m.song.tempo,
                      int(m.seq.transport().position / mini::step % 32),
                      int(m.drops),
                      gates(0),
                      gates(3),
                      m.pedal[0],
                      m.pedal[2],
                      m.song.midi.wet[0],
                      m.song.midi.wet[3],
                      int(s.revision),
                      (s.eligible & r117::C) ? 1 + s.live.room : 0,
                      s.pending(),
                      int(peak),
                      int(wetPeak),
                      int(k),
                      int(player.completed),
                      int(player.conflicts),
                      int(player.rejected),
                      m.recording,
                      int(m.queued),
                      int(player.bank)};
  return index < sizeof(vals) / sizeof(vals[0]) ? vals[index] : 0;
}
API int16_t *render(unsigned blocks) {
  if (blocks > 64)
    return nullptr;
  peak = wetPeak = 0;
  for (unsigned i = 0; i < blocks; i++, k++) {
    player.drain(host);
    auto *out = output + i * 96;
    const auto prev = rack.read().revision;
    rack.begin(k, boots);
    controls.begin(k);
    if (remote) {
      if (prev != rack.read().revision) {
        echo.reset();
        echo.setRoom(rack.read().live.room);
      }
      mix(out);
    } else
      player.render(out);
    for (unsigned j = 0; j < 96; j++)
      peak = std::max(peak, unsigned(std::abs(int(out[j]))));
  }
  sample();
  return output;
}
