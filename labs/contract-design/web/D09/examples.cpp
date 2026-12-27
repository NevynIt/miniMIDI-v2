#include "offline.hpp"
using namespace cue;

void rehearsal() {
  Endpoint<ByteStream> endpoint(17);
  auto session = endpoint.attach();
  ui::Peer peer(endpoint);
  Changes state(Beat{});
  Offline engine;
  engine.init(script);
  Task<Offline> task(engine);
  constexpr calls::Bound<&Task<Offline>::rr> unqualified{
      11, calls::Path::service, 1, 0};
  assert(!prepare(task, unqualified, 100, 500));
  Click click;
  assert(task.rr() == Result::idle);
  unsigned yields = 0;
  while (task.phase() == Phase::ready) {
    assert(++yields < 1000);
    assert(task.offline() == Result::ok);
    click.applied = state.read();
    assert(click.block(yields - 1) == Result::ok &&
           click.output.sample[0] == 8192);
    assert(state.read().get() == 1);
  }
  assert(yields > 2 && task.phase() == Phase::waiting &&
         engine.mail.request == 3);
  assert(task.offline() == Result::idle);
  assert(state.submit(peer, session, 1, 0, engine.mail.request) ==
         ui::Result::queued);
  assert(state.read().get() == 1);
  assert(click.block(yields) == Result::ok && click.output.sample[0] == 8192);
  auto r = state.step<apply>();
  click.applied = state.read();
  assert(click.block(yields + 1) == Result::ok &&
         click.output.sample[0] == 1024);
  assert(click.block(1500) == Result::ok && click.output.sample[0] == 8192);
  assert(r.result == ui::Result::applied && state.read().get() == 3);
  auto wrong = r;
  ++wrong.source.generation;
  assert(!engine.mail.accept(wrong, session, 1, state));
  assert(engine.mail.accept(r, session, 1, state) && task.wake() &&
         !task.wake());
  for (unsigned i = 0; i < 8 && task.phase() == Phase::ready; ++i)
    assert(task.offline() == Result::ok);
  assert(task.phase() == Phase::done && engine.answer == 3);
  assert(task.freeze() && endpoint.detach(session));
  assert(task.take() == &engine && !task.take());
  engine.close();
  Offline bad;
  bad.init("return cue(9)");
  Task<Offline> error(bad);
  assert(error.offline() == Result::fault && error.phase() == Phase::failed);
  assert(error.offline() == Result::idle && state.read().get() == 3);
  assert(error.freeze() && error.take() == &bad);
  bad.close();
  std::printf("cue=3 turns=%u task=%zu beat=%zu mail=%zu\n", yields,
              sizeof task, sizeof(Beat), sizeof(Mail));
}

void model() {
  using Job = Task<Expiry>;
  Expiry probe;
  Job job(probe);
  constexpr calls::Bound<&Job::rr> cost{11, calls::Path::service, 1, 500};
  assert(!prepare(job, cost, 500, 500) && !prepare(job, cost, 100, 499));
  assert(prepare(job, cost, 100, 500) && !job.take());
  const timing::Entry rr[] = {timing::Entry::bind<&Job::rr>(job, cost.cycles)};
  Click click;
  const timing::Entry pb[] = {timing::Entry::bind<&Click::block>(click, 500)};
  const timing::Plan plan[] = {
      {150000000, 48000, 500, 500, 10000, 5000, pb, rr}};
  timing::Core cores[1];
  assert(timing::Core::prepare(cores, plan));
  for (unsigned b = 0; b < 2; ++b) {
    probe.elapsed = 0;
    click.output = {};
    auto report =
        cores[0].tick(b, [&]() noexcept -> Cycles { return probe.elapsed; });
    assert(click.output.sample[0] == 8192);
    assert(report.turn == rr && report.rr == Result::ok && !report.rrOver);
    if (!b)
      assert(job.phase() == Phase::ready && probe.position == 4);
  }
  assert(job.phase() == Phase::done && probe.position == 7);
  assert(job.freeze());
  const timing::Plan off[] = {{150000000, 48000, 0, 0, 10000, 5000, {}, {}}};
  assert(timing::Core::prepare(cores, off, 2));
  assert(job.take() == &probe);
}
int main() {
  rehearsal();
  model();
}
