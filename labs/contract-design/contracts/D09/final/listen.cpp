#include "offline.hpp"
using namespace cue;
namespace {
float audio[96000];
unsigned turns, accent;
bool prepareCue(Changes &state, unsigned limit) {
  Endpoint<ByteStream> endpoint(17);
  auto session = endpoint.attach();
  ui::Peer peer(endpoint);
  Offline engine;
  engine.init(script);
  Task<Offline> task(engine);
  while (task.phase() == Phase::ready && turns < limit) {
    ++turns;
    if (task.offline() != Result::ok)
      break;
  }
  bool success = task.phase() == Phase::ready && turns == limit;
  if (task.phase() == Phase::waiting &&
      state.submit(peer, session, 1, 0, engine.mail.request) ==
          ui::Result::queued) {
    auto receipt = state.step<apply>();
    if (engine.mail.accept(receipt, session, 1, state) && task.wake()) {
      for (unsigned i = 0; i < 8 && task.phase() == Phase::ready; ++i) {
        if (task.offline() != Result::ok)
          break;
      }
      success =
          task.phase() == Phase::done && engine.answer == state.read().get();
    }
  }
  if (!task.freeze() || !endpoint.detach(session) || task.take() != &engine)
    return false;
  engine.close();
  return success;
}
} // namespace
extern "C" unsigned countTurns() { return turns; }
extern "C" unsigned selected() { return accent; }
extern "C" float *render(unsigned mode) {
  if (mode > 2)
    return nullptr;
  turns = 0;
  Changes state(Beat{});
  if (mode != 2 && !prepareCue(state, mode == 0 ? 1000 : 10))
    return nullptr;
  Click click;
  click.applied = state.read();
  accent = click.applied.get();
  // Ring each click with a short triangle tone. Lua has already closed.
  for (unsigned b = 0; b < 4; ++b) {
    if (click.block(b * 750) != Result::ok)
      return nullptr;
    for (unsigned i = 0; i < 24000; ++i) {
      int phase = (i * (b == 1 ? 10 : 12)) & 1023;
      int tri = phase < 256 ? phase : phase < 768 ? 512 - phase : phase - 1024;
      float fade = (23999 - i) / 24000.f;
      audio[b * 24000 + i] =
          tri * click.output.sample[0] * (fade * fade * fade / 8388608.f);
    }
  }
  return audio;
}
