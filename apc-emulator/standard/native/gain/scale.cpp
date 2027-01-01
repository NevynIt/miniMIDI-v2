#include "scale.hpp"

static constexpr bool valid(int percent) { return percent >= 0 && percent <= 100; }

int gain::set_control(int& percent, int code, int value) {
  if (code != 7) return mm::BadCommand;
  if (!valid(value)) return mm::BadValue;
  percent = value;
  return mm::Ok;
}

int gain::scale(const mm::AudioWindow input, mm::AudioWindow output, int percent) {
  // The host may also publish the parameter bank directly between calls.
  if (!valid(percent)) return mm::BadValue;
#if MM_FORMAT == 1
  // At 0..100%, a 32-bit product fits and the result always fits Q15.
  for (mm::u32 i = 0; i < mm::frames; ++i)
    output[i] = static_cast<mm::Sample>(input[i] * percent / 100);
#else
  const float factor = percent / 100.0f;
  for (mm::u32 i = 0; i < mm::frames; ++i)
    output[i] = mm::from_float(mm::to_float(input[i]) * factor);
#endif
  return mm::Ok;
}
