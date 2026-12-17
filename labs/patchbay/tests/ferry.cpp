#include "protocol.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <type_traits>
#include <cmath>

using namespace ferry;
using namespace patchbay;
#define REQUIRE(x)                                                                                 \
  do {                                                                                             \
    if (!(x)) {                                                                                    \
      std::fprintf(stderr, "%s:%d %s\n", __FILE__, __LINE__, #x);                                  \
      std::abort();                                                                                \
    }                                                                                              \
  } while (false)
static_assert(std::is_same_v<Parameter, int16_t> && std::is_same_v<AudioValue, int32_t>);
static_assert(sizeof(Frame) == 4);
using Bus = std::array<Frame, samples>;
static int transmissions = 0;
static void checkOut(int p, Event ev) {
  REQUIRE(p == 1 && ev.a == 60 && ev.cable == 0);
  transmissions++;
}
static void headroom() {
  auto engine = std::make_unique<Engine>();
  auto &e = *engine;
  Id from = e.node(), to = e.node();
  Id a = e.port(from, Side::source, Kind::audio, "A");
  Id b = e.port(from, Side::source, Kind::audio, "B");
  Id c = e.port(to, Side::sink, Kind::audio, "Output");
  auto &w = e.edit();
  REQUIRE(w.set({a, c}, true) == Error::ok && w.set({b, c}, true) == Error::ok);
  REQUIRE(e.submit() == Error::ok);
  AudioValue x[] = {INT32_MIN, INT32_MAX, 23761, -23761};
  AudioValue y[] = {-1, 1, 17171, -17171};
  auto mix = [&] {
    REQUIRE(e.begin(4) == Error::ok);
    REQUIRE(e.audio(a, x, 0) == Error::ok && e.audio(b, y, 0) == Error::ok);
    REQUIRE(e.run() == Error::ok);
  };
  mix();
  auto &out = e.block(c);
  REQUIRE(out.pcm[0] == INT32_MIN && out.pcm[1] == INT32_MAX);
  REQUIRE(out.pcm[2] == 40932 && out.pcm[3] == -40932);
  auto half = [](void *, Block &b, unsigned n, Parameter) {
    for (unsigned i = 0; i < n; ++i)
      b.pcm[i] /= 2;
  };
  REQUIRE(e.edit().chains[c].add({Kind::audio, half}) == Error::ok);
  REQUIRE(e.submit() == Error::ok);
  mix();
  REQUIRE(out.pcm[2] == 20466 && out.pcm[3] == -20466);
}
static void controls() {
  auto rig = std::make_unique<Rig>();
  auto &r = *rig;
  REQUIRE(r.init());
  auto cmd = [&](const char *text) {
    Edit edit{};
    REQUIRE(parse(text, edit) && r.edit(edit));
  };
  Edit tmp{};
  for (auto bad : {"wire 6 1", "wire 3 64", "audio 7 3", "audio 4 8", "scene 4", "scene -1",
                   "mix 128", "panic x", "start ", "tour 2", "fifth 3", ""})
    REQUIRE(!parse(bad, tmp));
  Bus in{}, out{};
  auto render = [&]() { REQUIRE(r.render(in.data(), out.data(), nullptr, 0)); };
  cmd("halt");
  for (auto &f : in)
    f = {23761, 17171};
  cmd("audio 0 1");
  cmd("audio 1 1");
  render();
  REQUIRE(r.engine.block(Left).pcm[0] == 40932);
  REQUIRE(out[0].l == 32767 && out[0].r == 0);
  cmd("swap");
  render();
  REQUIRE(out[0].l == 0 && out[0].r == 32767);
  cmd("wire 0 32");
  Event e{2, 0x90, 60, 101, 0};
  REQUIRE(r.render(nullptr, out.data(), &e, 1, checkOut));
  REQUIRE(transmissions == 1);
  cmd("scene 3");
  render();
  REQUIRE(r.status().delayed == 1);
  auto revision = r.status().revision;
  cmd("mix 54");
  render();
  REQUIRE(r.status().revision == revision && r.status().map.mix == 54);
  cmd("panic");
  cmd("audio 6 3");
  cmd("wire 0 33");
  REQUIRE(r.render(in.data(), out.data(), &e, 1, checkOut));
  REQUIRE(r.status().muted && r.status().delayed == 0 && transmissions == 1);
  for (auto f : out)
    REQUIRE(!f.l && !f.r);
  cmd("resume");
  render();
  for (auto f : out)
    REQUIRE(!f.l && !f.r);
  cmd("audio 0 4");
  cmd("audio 6 2");
  cmd("mix 127");
  in = {};
  in[0].l = 20000;
  render();
  in = {};
  for (unsigned i = 1; i < 282; ++i)
    render();
  REQUIRE(out[16].r > 2000 && out[16].l == 0);
  cmd("panic");
  cmd("resume");
  for (unsigned i = 0; i < 300; ++i) {
    render();
    for (auto f : out)
      REQUIRE(!f.l && !f.r);
  }
  cmd("tour 1");
  cmd("start");
  cmd("fifth 1");
  render();
  REQUIRE(!r.status().tour && r.engine.block(Call).count == 2);
  REQUIRE(r.engine.block(Call).events[0].a == 62 && r.engine.block(Call).events[1].a == 69);
  for (int i = 0; i < 100; ++i)
    render();
  REQUIRE(r.status().position == 1);
  cmd("halt");
  render();
  REQUIRE(!r.status().playing && r.status().position == 1);
  for (unsigned i = 0; i < 6; ++i)
    REQUIRE(r.edit({Wire, uint8_t(i), 63}));
  for (unsigned i = 0; i < 7; ++i)
    REQUIRE(r.edit({Audio, uint8_t(i), 7}));
  render();
  REQUIRE(r.engine.active().count == 57);
  REQUIRE(r.status().delayed == 1 && !r.status().errors);
}
static void little(FILE *out, uint32_t x, int n = 4) {
  while (n--) {
    std::fputc(x & 255, out);
    x >>= 8;
  }
}
static void show(const char *wav) {
  auto rig = std::make_unique<Rig>();
  REQUIRE(rig->init());
  FILE *fp = wav ? std::fopen(wav, "wb") : nullptr;
  if (wav)
    REQUIRE(fp);
  if (fp) {
    constexpr unsigned size = section * 4 * 4;
    std::fwrite("RIFF", 1, 4, fp);
    little(fp, size + 36);
    std::fwrite("WAVEfmt ", 1, 8, fp);
    little(fp, 16);
    little(fp, 1, 2);
    little(fp, 2, 2);
    little(fp, rate);
    little(fp, rate * 4);
    little(fp, 4, 2);
    little(fp, 16, 2);
    std::fwrite("data", 1, 4, fp);
    little(fp, size);
  }
  Bus out{};
  unsigned clipped = 0;
  for (unsigned scene = 0; scene < 4; ++scene) {
    double l = 0, r = 0, difference = 0;
    unsigned peak = 0;
    for (unsigned i = 0; i < section / samples; ++i) {
      REQUIRE(rig->render(nullptr, out.data(), nullptr, 0));
      auto s = rig->status();
      REQUIRE(s.scene == scene && s.delayed == unsigned(scene == 3) && s.dropped == 0 &&
              s.errors == 0 && s.playing);
      REQUIRE(rig->engine.calls(rig->engine.portInfo(Kit).owner) ==
              i + 1 + scene * (section / samples));
      for (auto f : out) {
        peak = std::max({peak, unsigned(std::abs(f.l)), unsigned(std::abs(f.r))});
        l += double(f.l) * f.l;
        r += double(f.r) * f.r;
        difference += double(f.l - f.r) * (f.l - f.r);
        clipped += f.l == 32767 || f.r == 32767 || f.l == -32768 || f.r == -32768;
        if (fp) {
          little(fp, uint16_t(f.l), 2);
          little(fp, uint16_t(f.r), 2);
        }
      }
    }
    std::printf("Scene %u, peak %u, RMS L/R %.0f %.0f, side RMS %.0f\n", scene, peak,
                std::sqrt(l / section), std::sqrt(r / section), std::sqrt(difference / section));
    REQUIRE(l > section * 1e4 && r > section * 1e4 && difference > section * 1e3);
  }
  REQUIRE(!clipped);
  REQUIRE(rig->render(nullptr, out.data(), nullptr, 0));
  REQUIRE(!rig->status().scene && !rig->status().delayed && rig->status().revision == 5);
  if (fp)
    REQUIRE(std::fclose(fp) == 0);
}
// A virtual serial cable for Chromium. Use the same parser, wire format,
// instruments and renderer as the Pico. Each status advances 64 blocks.
static void console() {
  auto rig = std::make_unique<Rig>();
  REQUIRE(rig->init());
  Snapshot snapshot;
  Bus out{};
  char line[128];
  while (std::fgets(line, sizeof line, stdin)) {
    line[std::strcspn(line, "\r\n")] = 0;
    bool query = !std::strcmp(line, "status");
    Edit edit{};
    Event key{};
    bool note = keyCommand(line, key);
    if (!query && !note && !(parse(line, edit) && rig->edit(edit))) {
      std::puts("ERR");
    } else {
      unsigned n = query ? 64 : 1;
      while (n--) {
        REQUIRE(rig->render(nullptr, out.data(), note ? &key : nullptr, note ? 1 : 0));
        ++snapshot.blocks;
      }
      if (query) {
        snapshot.show = rig->status();
        char reply[replySize];
        auto bytes = statusLine(reply, snapshot);
        REQUIRE(bytes);
        std::fwrite(reply, 1, bytes, stdout);
      } else
        std::puts("OK");
    }
    std::fflush(stdout);
  }
}
int main(int argc, char **argv) {
  if (argc == 2 && !std::strcmp(argv[1], "--serial")) {
    console();
    return 0;
  }
  headroom();
  controls();
  show(argc > 1 ? argv[1] : nullptr);
  std::printf("PASS Fixed16 · one full tour, %u stereo frames, no clipping. Rig %zu B\n",
              section * 4, sizeof(Rig));
}
