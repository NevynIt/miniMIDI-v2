#include "support.hpp"
#include <cassert>
#include <cstdio>
using namespace cliplog;
using calls::Status;

constexpr Cycles hz = 150000000, rate = 48000;
static_assert(period(hz, rate) == 100000 && Counter::work.rate == rate);

// Supply observations, never select or invoke a scheduled operation here.
template <class... T> Report observe(Core &core, Block b, T... samples) {
  const Cycles times[] = {Cycles(samples)...};
  unsigned n = 0;
  auto report = core.tick(b, [&]() noexcept -> Cycles {
    assert(n < sizeof...(samples) && (!n || times[n] >= times[n - 1]));
    return times[n++];
  });
  assert(report.accepted && n == sizeof...(samples));
  return report;
}

struct Stall {
  Result run(Block) noexcept {
    std::puts("entered");
    std::fflush(stdout);
    volatile unsigned heartbeat = 0;
    for (;;)
      ++heartbeat;
  }
};
int main(int argc, char **) {
  if (argc > 1) {
    Stall stall;
    const Entry blocked[] = {Entry::bind<&Stall::run>(stall, 1000)};
    const Plan p[] = {{hz, rate, 1000, 0, 0, 100, blocked, {}}};
    Core c[1];
    assert(Core::prepare(c, p));
    (void)c[0].tick(0, []() noexcept -> Cycles { return 0; });
    return 1;
  }
  Scene scene;
  Recorder rec;
  unsigned snapshot = 0;
  assert(rec.job.prepare({&snapshot}) == Result::ok);
  const Entry load[] = {Entry::bind<&Scene::collect>(scene, 4000)};
  const Entry pb[] = {Entry::bind<&Recorder::scan>(rec, scanCost.cycles)};
  const Entry log[] = {Entry::bind<&Recorder::report>(rec, 2000)};
  const Plan plans[] = {{hz, rate, 0, 4000, 30000, 6000, {}, load},
                        {hz, rate, 1000, 2000, 14000, 6000, pb, log}};
  Core cores[2];
  assert(Core::prepare(cores, plans));
  Plan bad[] = {plans[0], plans[1]};
  bad[1].pb = 999;
  assert(!Core::prepare(cores, bad));
  bad[1] = plans[1];
  bad[0].turns = log;
  assert(!Core::prepare(cores, bad));
  assert(plans[0].turns.fitsLead(1, 64, 160));
  assert(!plans[0].turns.fitsLead(1, 64, 159));

  hal::Input::Request transfer{};
  hal::Input::Ticket echo{};
  assert(scene.lane.submit(0, 2048, scene.ticket) == Status::accepted);
  assert(scene.lane.start(transfer, echo) == Status::ok);
  Cadence required(1, 2);
  auto a = observe(cores[0], 0, 100, 500, 600);
  assert(a.turn == load && a.rr == Result::idle && !scene.published.data);
  assert(!required.missed(0, a.rr == Result::ok));
  rec.input.sample[1] = 32767;
  auto b = observe(cores[1], 0, 100, 900, 950, 1250, 1300);
  assert(b.turn == log && !b.failed && !b.pbOver && !b.late && snapshot == 1);

  // Simulated DMA retirement. No access to the page from the audio core.
  transfer.data[0] = 42;
  for (unsigned i = 1; i < transfer.bytes; ++i)
    transfer.data[i] = 0;
  assert(scene.lane.finish(echo, transfer.bytes) == Status::ok);
  a = observe(cores[0], 1, 60001, 61000);
  assert(a.deferred && !a.turn && !a.late && required.missed(1, false));
  assert(!scene.published.data);
  rec.input.sample[2] = -32768;
  b = observe(cores[1], 1, 100, 1101, 1150, 1200);
  assert(b.pbOver && b.deferred && !b.late && !b.turn && snapshot == 1);

  a = observe(cores[0], 2, 10, 410, 500);
  assert(a.turn == load && a.rr == Result::ok && required.missed(2, true));
  assert(scene.published.bytes == 2048 && scene.published.data[0] == 42);
  rec.input = {};
  b = observe(cores[1], 2, 10, 810, 850, 1150, 1200);
  assert(b.turn == log && snapshot == 2 && !b.pbOver);
  // No more scene requests. Retire the loader before another turn.
  const Plan minimal[] = {{hz, rate, 0, 0, 30000, 6000, {}, {}},
                          {hz, rate, 1000, 0, 14000, 6000, pb, {}}};
  assert(Core::prepare(cores, minimal, 3));
  a = observe(cores[0], 3, 100);
  assert(!a.turn && !a.late);
  // Independent sample after mandatory work and publication.
  const Cycles tail = 100001;
  assert(tail > period(hz, rate));
  b = observe(cores[1], 3, 20, 100001, 100010);
  assert(b.late && b.pbOver && !b.turn);
  assert(!cores[1].tick(3, []() noexcept -> Cycles { return 0; }).accepted);
  rec.job.stop();
  std::printf(
      "ok period=100000 snapshot=%u miss late core=%zu entry=%zu cadence=%zu\n",
      snapshot, sizeof(Core), sizeof(Entry), sizeof(Cadence));
}
