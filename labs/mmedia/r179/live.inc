#include "control.hpp"
void liveTest(const char *image) {
  using namespace sim;
  disk.bytes = file(image);
  restart();
  assert(crossing::mount(medium.current(), medium.store()));
  auto block = [](bool quiet) {
    auto p = render();
    if (quiet)
      for (int i = 0; i < 960; i++)
        assert(!p[i]);
  };
  block(true);
  assert(cmd(0, 1) && cmd(3, 1));
  mute(1);
  for (int i = 0; i < 15; i++)
    block(true);
  int state[352];
  unsigned char lamps[293];
  view(state, lamps, 0);
  assert(state[6]);
  mute(0);
  assert(cmd(3, 0));
  assert(!cmd(7, 11) && cmd(7, 1) && cmd(12, 1, 60, 101));
  auto run = []() {
    std::vector<short> data;
    for (int i = 0; i < 100; i++) {
      auto p = render();
      data.insert(data.end(), p, p + 960);
    }
    return data;
  };
  unsigned t0 = disk.us;
  auto first = run();
  unsigned t1 = disk.us;
  assert(cmd(12, 1, 60, 0) && cmd(10, 1, -2) && cmd(10, 2, 2) && cmd(8) &&
         cmd(12, 2, 69, 100));
  auto second = run();
  unsigned t2 = disk.us;
  assert(second != first && cmd(12, 2, 69, 0) && cmd(5, 0));
  auto sink = medium.begin();
  assert(medium.commit(crossing::commit(sink)));
  restart();
  assert(crossing::mount(medium.current(), medium.store()));
  block(true);
  assert(cmd(0, 1) && cmd(5, 1));
  assert(run() == second);
  assert(cmd(5, 0) && cmd(9) && cmd(5, 1));
  assert(run() == first);
  assert(cmd(1));
  block(true);
  printf("R178 live mute, 11s refused, 1s print+overdub, restart, exact Undo. "
         "Slow USB service model %u/%u us\n",
         t1 - t0, t2 - t1);
}
