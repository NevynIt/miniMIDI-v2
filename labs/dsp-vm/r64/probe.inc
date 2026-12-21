// Run in the complete Studio harness before its usual project tests.
{
  engine::Frame silence[64]{}, stereo[64]{};
  engine::Midi on[] = {{1, 9, 144, 69, 127}, {2, 9, 144, 69, 65}};
  engine::Midi off[] = {{1, 8, 128, 69, 0}, {2, 8, 128, 69, 0}};
  engine::Midi panic[] = {{4, 0, 0, 0, 0}};
  int attack = 0, release = 0;
  unsigned hash = 2166136261u;
  for (int k = 0; k < 260; ++k) {
    auto list = k == 1     ? engine::Events(on)
                : k == 100 ? engine::Events(off)
                           : engine::Events{};
    assert(engine::process(silence, stereo, list));
    for (auto f : stereo) {
      auto x = f.sample[0];
      assert(x == f.sample[1]);
      if (k == 0 || k >= 251)
        assert(!x);
      if (k < 100)
        attack = std::max(attack, std::abs(int(x)));
      else
        release = std::max(release, std::abs(int(x)));
      hash = (hash ^ uint16_t(x)) * 16777619u;
    }
  }
  assert(attack > 500 && release > 100 && release < attack);
  assert(engine::process(silence, stereo, on));
  assert(engine::process(silence, stereo, panic));
  for (auto f : stereo)
    assert(!f.sample[0] && !f.sample[1]);
  printf("R64 Studio stereo %08x attack %d release %d\n", hash, attack,
         release);
  assert(factory(0));
  configure();
  engine::reset();
}
