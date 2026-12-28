#include "voice.hpp"
namespace voices {
const Table shared = {{
#include "wave.inc"
                      },
                      {
#include "pitch.inc"
                      }};
static_assert(sizeof(State) == 8 && sizeof(shared) == 1536);
extern "C" __attribute__((noinline)) void
sound(State &s, const Table &t, Action &a, int32_t *sum) noexcept {
  if (a.fresh) {
    s = {};
    a.fresh = 0;
  }
  for (unsigned i = 0; i < 32; i++) {
    s.level = p229_env(s.level, !a.tail);
    if (!s.level) {
      a.velocity = 0;
      break;
    }
    auto x = p229_osc(&s.phase, t.pitch[a.key], t.wave, 26 * 128);
    s.pole = p229_pole(s.pole, x, 512 + 72 * 254);
    sum[i] += mm208_mul(s.pole, (s.level * a.velocity) >> 6);
  }
}
} // namespace voices
