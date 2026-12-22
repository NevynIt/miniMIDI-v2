// Memory-only adapters for R110 rev 6. One WASM instance is one board.
// No TinyUSB, CDC command interpreter, card driver, or storage code is linked.
#include "r96/host.hpp"

#include "r105/answer.hpp"
#include <cassert>
#include <emscripten/emscripten.h>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
using r96::Origin;
constexpr Origin sim = Origin::Sim;
unsigned mode = 4;
static uint32_t ticks;
uint32_t time_us_32() { return ticks * 1000; }
struct Memory {
  bool device() { return true; }
  bool pio() { return true; }
} bus;
r96::Host<Memory> host(bus);
struct {
  unsigned mode{}, muted{}, frames{}, wait{};
} iso;
namespace halo {
struct Bus {
  void begin() {}
};
} // namespace halo
namespace r113 {
enum class Bank { USB, Flash, Synth };
struct PlayerView {
  template <class... T> void publish(const T &...) {}
};
} // namespace r113
namespace r135 {
enum class Key { Open, Cancel };
}
namespace samples {
uint32_t update(uint32_t sum, const uint8_t *b, unsigned n) {
  while (n--) {
    sum ^= *b++;
    for (int k = 0; k < 8; ++k)
      sum = (sum >> 1) ^ ((sum & 1) ? 0xedb88320u : 0);
  }
  return sum;
}
} // namespace samples
struct LiveOnly {
  bool shift[r96::origins]{}, panic{};
  struct {
    unsigned pc{}, bravo{}, notes{}, pads{};
  } stats;
  struct {
    void post(r135::Key) { assert(false); }
  } mail;
  void retire(unsigned) {}
  void stop(bool lock) { panic = lock; }
  void input(const r96::Event &) { assert(false); }
} engine;
#include "travel.inc"

static unsigned pc, panelId, peak, nz, hash, attacks, clips, lastPeak;
static int16_t pcm[96 * 64];
API void init(int worker) {
  travel::init();
  travel::delta.enabled = worker;
  assert(host.begin(true));
  pc = host.pc();
}
API int packet(int panel, int s, int key, int value, int other) {
  if (panel < 0 || panel > 1 || key < 0 || key > 127 || value < 0 ||
      value > 127 || (s != 128 && s != 144 && s != 176))
    return 0;
  if (other && !panelId)
    panelId = host.mount(0, 0x09e8, 0x004e, 2, 2);
  return host.receive(other ? panelId : pc,
                      {uint8_t(panel * 16 + (s >> 4)), uint8_t(s), uint8_t(key),
                       uint8_t(value)},
                      time_us_32());
}
// USB removal is separate from closing a browser or a Web MIDI port.
API void detach(int other) {
  auto &id = other ? panelId : pc;
  if (id)
    assert(host.detach(id));
  id = other ? 0 : host.pc();
}
API void clearMeter() { peak = nz = hash = 0; }
API int16_t *render(unsigned blocks) {
  assert(blocks <= 64);
  lastPeak = 0;
  for (unsigned k = 0; k < blocks; ++k) {
    auto &d = travel::delta;
    if (d.wire.state.load() == r105::Exchange::Posted) {
      d.wire.packet = halo::compose(d.wire.packet, 17);
      d.wire.state.store(r105::Exchange::Returned);
    }
    travel::drain(engine, 0);
    int16_t l[48]{}, r[48]{};
    travel::render(l, r);
    auto &m = travel::player.p.m;
    if (!m.panic) {
      auto &b = m.patch.block(m.to[2]);
      for (int i = 0; i < b.count; i++) {
        auto &e = b.events[i];
        if (e.attack()) {
          attacks += e.origin == m.from[0] || e.origin == m.from[m.direct + 2];
          clips += e.origin == m.from[6];
        }
      }
    }
    for (unsigned i = 0; i < 48; i++) {
      auto x = l[i], y = r[i];
      pcm[k * 96 + i * 2] = x;
      pcm[k * 96 + i * 2 + 1] = y;
      lastPeak = std::max(lastPeak, unsigned(std::max(abs(x), abs(y))));
      if (x || y) {
        nz++;
        hash =
            (hash * 16777619u) ^ ((unsigned(uint16_t(x)) << 16) | uint16_t(y));
      }
    }
    peak = std::max(peak, lastPeak);
    ++ticks;
  }
  return pcm;
}
API const char *inspect() {
  auto &p = travel::player;
  auto &m = p.p.m;
  auto t = m.seq.transport();
  unsigned held = 0, down = 0, keys = 0;
  for (auto &v : m.voice)
    if (v.src == 0 || v.src == m.direct + 2) {
      held += v.held;
      down += v.down;
      if (v.held)
        keys |= 1u << (v.key % 32);
    }
  unsigned route = ~samples::update(
      ~0u, reinterpret_cast<uint8_t *>(&m.song.midi), sizeof m.song.midi);
  static char out[1024];
  snprintf(
      out, sizeof out,
      R"({"ms":%u,"playing":%u,"run":%u,"position":%llu,"panic":%u,"show":%u,"page":%u,"master":%u,"published":%u,"held":%u,"gates":%u,"down":%u,"keys":%u,"pedal":%u,"notes":%u,"pads":%u,"pc":%u,"attacks":%u,"clips":%u,"conflicts":%u,"drops":%u,"session":%u,"keyOwner":%u,"panelOwner":%u,"route":%u,"peak":%u,"lastPeak":%u,"nz":%u,"hash":%u,"crc":%u,"flash":%u})",
      ticks, unsigned(t.playing), unsigned(t.run),
      (unsigned long long)t.position, unsigned(m.panic), unsigned(p.showing),
      unsigned(p.p.page), unsigned(m.song.master), travel::master.load(), held, travel::delta.held.load(),
      down, keys, unsigned(m.pedal[0] || m.pedal[m.direct + 2]),
      engine.stats.notes, engine.stats.pads, engine.stats.pc, attacks, clips,
      p.conflicts, unsigned(m.drops) + host.count[r96::slot(Origin::Pc)].drops,
      pc, p.owner[0], p.owner[1], route, peak, lastPeak, nz, hash,
      travel::crc.load(), m.attacks.hits[1]);
  return out;
}
