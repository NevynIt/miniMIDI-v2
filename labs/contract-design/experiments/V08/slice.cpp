#ifdef NDEBUG
#error Validation requires assertions
#endif
#include "D07/final/contract.hpp"
#include "D08/final/contract.hpp"
#include "D11/final/contract.hpp"
#include "D12/final/contract.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace minimidi;
using processing::Result;
namespace net = distributed;
namespace plan = planning;
using namespace timing;
using U = unsigned;
struct Frame {
  float pcm;
  U cuts, control, mask;
};
struct Trace {
  Frame frames[24000];
  U events[128], count, pb, rr;
};
static Trace trace;
static void route(Frame &f, float x, U lane) noexcept {
  f.pcm += x;
  f.mask |= 1u << lane;
}
constexpr calls::Bound<route> cost{1, calls::Path::block, 1, 2};
static_assert(cost.fits(1, calls::Path::block, 1, 2));
struct Kernel {
  struct Setup {
    U lane;
  };
  struct Ports {
    const MidiWindow &midi;
    Frame *out;
    int flip;
  };
  static constexpr processing::Work work{1, 0, 1,
                                         1, 0, processing::Entries::pb};
  static bool valid(Setup s) { return s.lane < 5; }
  int key = -1, amp = 0;
  U phase = 0;
  Result process(Setup s, Block, const Ports &p) noexcept {
    U j = 0;
    for (U i = 0; i < 32; i++) {
      auto &f = p.out[i];
      while (j < p.midi.size() && p.midi[j].offset == i) {
        auto e = p.midi[j++];
        if (e.port != s.lane)
          continue;
        auto m = e.message;
        if (m.status == 0x80) {
          if (key == m.a)
            key = -1;
          continue;
        }
        if (key >= 0)
          f.cuts |= 1u << s.lane;
        key = m.a;
        phase = 0;
        amp = s.lane >= 2 ? 900 : s.lane == 1 ? 2048 : key == 3 ? p.flip : 4096;
        if (!amp)
          key = -1;
        else
          amp *= m.b;
      }
      if (key >= 0) {
        float x = float(amp / 127.0 / 32768);
        if (s.lane >= 2)
          x *= ((phase++ / (92 - 8 * s.lane)) % 2) ? 1 : -1;
        route(f, x, s.lane);
      }
    }
    return Result::ok;
  }
};
using Cache = storage::Window<int16_t, 1, 1, 2>;
struct Voice {
  processing::Job<Kernel> job;
  const MidiWindow &m;
  const int &flip;
  Result run(Block b) noexcept {
    trace.pb++;
    return job.pb(b, {m, trace.frames + 32 * b, flip});
  }
};
struct Service {
  Cache c{0, 2};
  Cache::Request req{};
  Cache::Ticket t{};
  interaction::Value<struct Gain, 0, 127> gain;
  int flip = 0;
  bool missing;
  Result step() noexcept {
    auto n = trace.rr++;
    if (!n) {
      assert(gain.set(96) && !gain.set(128));
      assert(c.start(req, t) == calls::Status::ok && !c.front());
    } else if (n == 1) {
      *req.data = missing ? 0 : -8192;
      assert(c.finish(t, 2) == calls::Status::ok);
      flip = *c.front();
      assert(c.advance());
    }
    return Result::ok;
  }
};
using Wire = net::Payload<41>;
Wire source(U b, bool chord, bool scene) {
  Wire w{};
  auto add = [&](U f, U lane, U key, U vel) {
    if (f / 32 != b)
      return;
    U n = w.bytes[0]++;
    assert(n < 10);
    auto a = w.bytes + 1 + n * 4;
    a[0] = f % 32;
    a[1] = lane;
    a[2] = key;
    a[3] = vel;
  };
  if (scene) {
    // Two scenes, each a chain of pattern fragments.
    struct Pattern {
      U length, offset, lane, key, velocity, draw;
    };
    constexpr Pattern patterns[] = {{16, 0, 0, 1, 127, 0},
                                    {16, 15, 1, 2, 127, 13},
                                    {64, 0, 0, 2, 64, 0},
                                    {32, 0, 0, 2, 0, 0}};
    constexpr U scenes[][2] = {{0, 1}, {2, 3}};
    U start = 0;
    for (auto &chain : scenes)
      for (auto index : chain) {
        auto p = patterns[index];
        if (index == 2)
          add(start, 1, 2, 0);
        if (p.draw < 50)
          add(start + p.offset, p.lane, p.key, p.velocity);
        if (index == 2) {
          constexpr U alternateDraw = 91;
          if (alternateDraw < 50)
            add(start + 1, 1, 3, 127);
        }
        start += p.length;
      }
  } else {
    add(0, 1, 1, 127);
    if (chord)
      for (U i = 0; i < 3; i++)
        add(0, 2 + i, 48 + (i == 2 ? 12 : i * 7), 127);
    for (U base : {0u, 12000u}) {
      add(base, 0, 1, 127);
      add(base + 3000, 0, 2, 64);
      add(base + 3100, 0, 1, 0);
      add(base + 7000, 0, 3, 127);
      add(base + 7100, 0, 2, 0);
    }
  }
  return w;
}
bool admit(U n, U reserve) {
  using namespace planning;
  native::Target target{1, 1, 1};
  native::Module modules[] = {{target, native::Binding::context, {}, {}}};
  Resource memory[] = {{Kind::sram, 65536}};
  Claim claims[] = {{1, 0, 0, 65536}};
  Demand demand[] = {{1, 1, n, 5}};
  Budget cores[] = {{48000000, reserve, 500, 500, 500}};
  U reach[] = {0};
  planning::Job jobs[6]{};
  for (U i = 0; i < n; i++)
    jobs[i] = {i + 1, 0, Path::block, 500, reach};
  jobs[n] = {n + 1, 0, Path::turn, 500, reach};
  Node node{target, 48000, modules,       memory, claims,
            demand, cores, {jobs, n + 1}, {},     {}};
  Build id{{
#include "profile.inc"
}, n};
  return assess(node, id, {id, Grade::replay}).issue == Issue::none;
}
template <U N, bool remote, size_t... I>
void execute(bool missing, bool scene, std::index_sequence<I...>) {
  std::memset(&trace, 0, sizeof trace);
  assert(admit(N, 500 * N) && !admit(N, 500 * N - 1));
  MidiWindow midi{};
  Service service{};
  service.missing = missing;
  Voice voices[N] = {{{}, (void(I), midi), service.flip}...};
  Entry pb[] = {Entry::bind<&Voice::run>(voices[I], 500)...};
  Entry turns[] = {Entry::bind<&Service::step>(service, 500)};
  Plan plans[] = {{48000000, 48000, 500 * N, 500, 500, 500, pb, turns}};
  Core cores[1];
  assert(Core::prepare(cores, plans));
  for (U i = 0; i < N; i++) {
    assert(voices[i].job.prepare({5}) == Result::invalid);
    assert(voices[i].job.prepare({i}) == Result::ok);
  }
  net::Worker worker(1);
  net::Ticket ticket{};
  net::Grant grant{};
  if constexpr (remote) {
    U image = N, loaded = 0;
    assert(worker.select(1, N, sizeof image, ticket));
    assert(!worker.ready(ticket));
    loaded = image;
    assert(worker.wrote(ticket, 0, sizeof loaded) && loaded == N &&
           worker.ready(ticket));
    assert(!worker.start(ticket, 1, grant) && worker.start(ticket, 0, grant));
  }
  net::Route link{grant, 1, 2};
  net::Sender<41> tx(link);
  net::Receiver<41, 4> rx(link, 2);
  constexpr U lead = remote ? 2 : 0;
  U blocks = scene ? 4 : 750;
  for (U now = 0; now < blocks + lead; now++) {
    Wire w{};
    if (now < blocks) {
      w = source(now, N == 5, scene);
      if constexpr (remote) {
        net::Packet<41> packet;
        assert(tx.send(now, w, packet));
        assert(rx.receive(packet) == net::Result::ok);
        if (!now) {
          assert(rx.receive(packet) == net::Result::duplicate);
          packet.ticket.generation++;
          assert(rx.receive(packet) == net::Result::stale);
        }
      }
    }
    if (now < lead)
      continue;
    U b = now - lead;
    if constexpr (remote)
      assert(rx.take(now, w) == net::Result::ok);
    midi.clear();
    for (U i = 0; i < w.bytes[0]; i++) {
      auto a = w.bytes + 1 + 4 * i;
      assert(midi.append(a[1], {Byte(a[3] ? 144 : 128), a[2], a[3]}, a[0]) ==
             Delivery::ok);
      trace.events[trace.count++] =
          ((32 * b + a[0]) << 17) | (a[1] << 14) | (a[2] << 7) | a[3];
    }
    auto r = cores[0].tick(b, [] { return 0u; });
    assert(r.accepted && !r.failed && !r.deferred && !r.late);
    for (U k = 0; k < 32; k++) {
      auto &f = trace.frames[32 * b + k];
      f.control = scene && b ? service.gain.get() : 127;
      if (f.control != 127)
        f.pcm *= f.control / 127.f;
    }
  }
  assert(trace.pb == blocks * N && trace.rr == blocks && !service.c.pending() &&
         !service.c.ready());
  if constexpr (remote) {
    assert(rx.cursor() == blocks + lead);
    assert(worker.isolate(ticket) && !worker.live(ticket));
  }
  for (auto &v : voices) {
    v.job.stop();
    assert(v.job.pb(0, {midi, nullptr, 0}) == Result::stopped);
  }
}
template <U N, bool remote> void run(bool m, bool s) {
  execute<N, remote>(m, s, std::make_index_sequence<N>{});
}
extern "C" Trace *replay(U mode, U remote) {
  if (mode == 4) {
    if (remote)
      run<5, true>(false, false);
    else
      run<5, false>(false, false);
  } else if (remote)
    run<2, true>(mode % 2, mode == 5);
  else
    run<2, false>(mode % 2, mode == 5);
  return &trace;
}
#ifndef __EMSCRIPTEN__
int main() {
  for (U i = 0; i < 6; i++)
    for (U j = 0; j < 2; j++)
      fwrite(replay(i, j), sizeof trace, 1, stdout);
}
#endif
