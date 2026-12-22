// Integration rehearsal for R164, all terminal sinks private.
#include "adapters.hpp"
#include "project.hpp"
#include "rack_adapter.hpp"
#include <cassert>
#include <cstdio>
using namespace r158;
using mm159::Sound;
using mm159::Status;
namespace {
constexpr unsigned nframes = 48000;
struct Buffer {
  int16_t pcm[2 * nframes]{};
  unsigned written{}, clocks{};
  static bool push(void *p, Frame start, unsigned n, const int16_t *x) {
    auto &b = *static_cast<Buffer *>(p);
    assert(start == b.written && start + n <= nframes);
    std::memcpy(b.pcm + 2 * start, x, 4 * n);
    b.written += n;
    return true;
  }
};
Buffer virtualTake, serialTake;
Byte bytes[maxBytes];
unsigned lengthBytes;
void perform(Buffer &output, bool restore) {
  RackAdapter<6, 3> a;
  a.context = &output;
  a.system = [](void *p, Byte c, const Event &e) {
    assert(c == 16 && e.status == 0xf8);
    ++static_cast<Buffer *>(p)->clocks;
    return true;
  };
  auto &rack = a.rack;
  Graph g(a.player(), mm159::Rate);
  Graph::Audio scratch;
  Project setup;
  assert(rack.applied(1) && !rack.applied(10));
  assert(rack.enable(10) == Status::ok && rack.load(2, Sound::Cascade) == Status::ok);
  if (!restore) {
    auto k = setup.add(11, Keys);
    setup.add(12, Keys);
    auto src = setup.add(13, Capture), dst = setup.add(14, Playback);
    setup.enabled = bit(1) | bit(2) | bit(10);
    setup.port[k].in.cables[0] = bit(1) | bit(2);
    setup.port[k].in.system = bit(16);
    setup.zone[0] = {0, 59, 12, 127};
    setup.zone[1] = {60, 127, 0, 127};
    assert(setup.stereo(src, dst));
    lengthBytes = save(setup, bytes, sizeof bytes);
    assert(lengthBytes);
  } else
    assert(load(bytes, lengthBytes, setup) == Code::Ok);
  assert(g.apply(setup) == Code::Ok);
  Ticket k, pads, src, sink;
  assert(g.attach({14, Playback}, {&output, nullptr, nullptr, Buffer::push}, sink) == Code::Ok);
  assert(g.attach({13, Capture, Path::Board}, a.capture(), src) == Code::Ok);
  assert(g.attach({12, Keys}, {}, pads) == Code::Ok);
  assert(g.attach({11, Keys, restore ? Path::Din : Path::Virtual}, {}, k) == Code::Ok);
  Decoder serial;
  auto send = [&](Byte s, Byte x, Byte y) {
    auto now = rack.frame();
    if (!restore)
      assert(g.receive(k, {now, s, x, y}) == Code::Ok);
    else {
      Byte msg[] = {s, x, y};
      for (unsigned i = 0; i < length(s); ++i)
        assert(serial.feed(g, k, now, msg[i]) == Code::Ok);
    }
  };
  auto to = [&](Frame end) {
    while (rack.frame() < end)
      assert(a.render(g, unsigned(std::min<Frame>(48, end - rack.frame())), scratch) == Code::Ok);
  };
  send(0x90, 48, 92);
  to(113);
  send(0x90, 67, 103);
  to(701);
  assert(g.receive(pads, {701, 0x99, 36, 110}) == Code::Ok);
  send(0xf8, 0, 0);
  to(2400);
  assert(rack.demand().voices == 3);
  auto old = rack.applied(2);
  assert(rack.load(2, Sound::Velvet) == Status::draining);
  assert(rack.load(3, Sound::Velvet) == Status::memory);
  assert(rack.applied(2) == old && g.patch().enabled == 515);
  send(0xb0, 64, 127);
  to(4813);
  assert(g.detach(k, 4813) == Code::Ok && g.held() == 1);
  to(7200);
  assert(g.receive(pads, {7200, 0x89, 36, 0}) == Code::Ok);
  to(16801);
  assert(g.play(1, {16801, 0x90, 48, 109}) == Code::Ok);
  to(21599);
  assert(g.play(1, {21599, 0x80, 48, 0}) == Code::Ok);
  to(33201);
  assert(!rack.demand().voices);
  assert(g.play(2, {33201, 0x90, 76, 108}) == Code::Ok);
  to(37211);
  assert(g.panic(37211) == Code::Ok);
  to(39719);
  assert(g.resume(39719) == Code::Ok);
  assert(g.play(1, {39719, 0x90, 52, 102}) == Code::Ok);
  to(42000);
  assert(g.play(1, {42000, 0x80, 52, 0}) == Code::Ok);
  to(nframes);
  assert(output.written == nframes && output.clocks == 1 && !a.refused && !g.held());
  assert(g.stats().releases == 2 && !rack.demand().voices && g.stats().xruns == 0);
}
} // namespace
int main() {
  perform(virtualTake, false);
  perform(serialTake, true);
  assert(!std::memcmp(virtualTake.pcm, serialTake.pcm, sizeof serialTake.pcm));
  auto &pcm = virtualTake.pcm;
  auto peak = [&](unsigned first, unsigned end) {
    int pk = 0;
    for (unsigned i = first * 2; i < end * 2; ++i)
      pk = std::max(pk, std::abs(int(pcm[i])));
    return pk;
  };
  assert(peak(0, 4813) > 0 && peak(37211, 39719) == 0 && peak(39719, 42000) > 0);
  unsigned last = nframes;
  while (last && !pcm[2 * last - 2] && !pcm[2 * last - 1])
    --last;
  assert(last < nframes);
  std::printf("R159 stereo equal=%u peak=%d last=%u panic-zeros=2508 PB01=%u CRC32=%08x\n", nframes,
              peak(0, nframes), last - 1, lengthBytes,
              unsigned(checksum(reinterpret_cast<Byte *>(pcm), sizeof pcm)));
}
