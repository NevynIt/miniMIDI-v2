#include "r18/host.hpp"
// The combined desktop test omits the firmware stack lease and project transport.
bool studio::runBig(bool (*action)()) { return action(); }
bool studio::locked() { return false; }
extern "C" const char *mm_r18_control(unsigned, unsigned, unsigned, unsigned, const band::Transfer *,
                                      const band::Transfer *);
static void verifyLive() {
  using namespace r18;
  using studio::cfg;
  band::stop();
  band::Transfer a, x;
  assert(compile(presets[1], 1, a).empty() && compile(presets[3], 4, x).empty());
  for (unsigned mode = 0; mode < 3; ++mode) {
    cfg = studio::Setup{};
    cfg.bank = 1;
    cfg.preset = 1;
    assert(studio::factory(1));
    engine::reset();
    Host ref;
    for (unsigned n : {0, 2}) {
      band::Transfer t;
      assert(compile(presets[n], n ? 4 : 1, t).empty());
      assert(band::load(t.bytes, t.size, t.slot));
    }
    assert(!mm_r18_control(1, 0, mode, 0, nullptr, nullptr));
    unsigned nonzero[2] = {}, mismatch = 0;
    engine::Frame in[64]{}, out[64]{};
    for (unsigned f = 0; f < 65536; f += 64) {
      if (f == 256) {
        assert(!mm_r18_control(2, 0, mode, Both, &a, &x));
        assert(!ref.live->stage(Both, &a, &x));
        assert(!mm_r18_control(3, 1024, mode, Both, nullptr, nullptr));
        assert(!ref.live->arm(1024, Policy(mode)));
      }
      if (f == 43008) {
        assert(!mm_r18_control(4, f, mode, Both, nullptr, nullptr));
        assert(!ref.live->arm(f, Policy(mode), true));
      }
      engine::Midi items[6];
      List l;
      if (f == 0 || f == 1024 || f == 8192 || f == 43520 || f == 47104) {
        bool off = f == 8192 || f == 47104;
        int first = f == 1024 ? 3 : 0;
        for (int i = first; i < (f == 0 ? 3 : 6); ++i) {
          unsigned k = l.n;
          items[k] = {1, uint8_t(off ? 8 : 9), uint8_t(off ? 128 : 144), uint8_t(50 + i * 3), 88};
          l.add({0, off ? E::Off : E::On, 1, 1, 50 + i * 3, 88});
        }
      }
      assert(engine::process(in, out, {items, l.n}));
      Output expected;
      assert(ref.live->process(f, l.span(), expected));
      assert(band::image(0) == ref.live->ids[0] && band::image(3) == ref.live->ids[1]);
      for (unsigned k = 0; k < N; ++k) {
        for (unsigned c = 0; c < 2; ++c)
          nonzero[c] += out[k].sample[c] != 0;
        mismatch += (out[k].sample[0] != expected.dry[k] || out[k].sample[1] != expected.wet[k]);
      }
    }
    assert(!mm_r18_control(0, 0, 0, 0, nullptr, nullptr));
    assert(nonzero[0] > 10000 && nonzero[1] > 10000 && !mismatch);
    printf("Unified Studio mode %u: 65536 frames, nonzero %u/%u, mismatches %u\n", mode, nonzero[0],
           nonzero[1], mismatch);
  }
}
