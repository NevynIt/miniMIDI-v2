#pragma once
#include "mini/sequencer.hpp"
#include <algorithm>

namespace mini::demo {
// One interpretation of the old list sketch. An entry waits its delta, then transforms
// the triggering key. A final delta determines the exact wrap or one-shot length.
struct Delta {
  uint16_t transform, wait;
};
struct Transform {
  int semitones, velocityPercent, gate;
};
template <size_t N, size_t K>
Result fromTrigger(Sequencer &s, Target target, Midi trigger, int ppq, const Delta (&list)[N],
                   const Transform (&mapping)[K]) {
  const Result invalid{Status::Invalid};
  if (!trigger.on() || trigger.a > 127 || trigger.b > 127 || ppq < 1 || ppq > 65535 || N < 2 ||
      N > maxRows + 1)
    return invalid;
  const auto last = list[N - 1].transform;
  if (last != 0 && last != 0xffff) return invalid;
  auto ticks = [&](Tick v) { return (v * beat + ppq / 2) / ppq; };
  Tick end = 0;
  for (size_t i = 0; i < N - 1; ++i) {
    const auto &e = list[i];
    if (!e.transform || e.transform > K || e.transform == 0xffff) return invalid;
    const auto &m = mapping[e.transform - 1];
    if (m.semitones < -127 || m.semitones > 127 || m.velocityPercent <= 0 || m.velocityPercent > 200 ||
        m.gate <= 0 || m.gate > 65535 || ticks(m.gate) > maxLength)
      return invalid;
    end += e.wait;
  }
  Pattern pattern;
  pattern.loop = last == 0xffff;
  pattern.length = ticks(end + list[N - 1].wait);
  if (ticks(end) >= pattern.length) return invalid;
  for (int i = 0; i < s.rows(); ++i) {
    Row r;
    s.row(i, r);
    if (r.target.track == target.track && r.target.slot == target.slot) return {Status::Busy};
  }
  if (s.pattern(target).curve.enabled) return {Status::Busy};
  if (s.rows() + int(N) - 1 > maxRows) return {Status::Full};
  auto ok = s.pattern(target, pattern);
  if (!ok) return ok;
  Tick cursor = 0;
  for (size_t i = 0; i < N - 1; ++i) {
    auto &m = mapping[list[i].transform - 1];
    cursor += list[i].wait;
    auto msg = trigger;
    msg.a = std::clamp(trigger.a + m.semitones, 0, 127);
    msg.b = std::clamp(trigger.b * m.velocityPercent / 100, 1, 127);
    ok = s.add(target, {ticks(cursor), ticks(m.gate), msg});
    if (!ok) return ok;
  }
  return ok;
}
} // namespace mini::demo
