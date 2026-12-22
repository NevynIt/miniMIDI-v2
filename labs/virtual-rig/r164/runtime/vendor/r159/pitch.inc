static constexpr auto usbPitch = [] {
  std::array<Phase, 128> table{};
  constexpr double semitone = 1.0594630943592953;
  double step = 440 * cycle / 48000;
  for (int k = 69; k >= 0; --k, step /= semitone)
    table[k] = Phase(step + .5);
  step = 440 * cycle / 48000;
  for (int k = 69; k < 128; ++k, step *= semitone)
    table[k] = Phase(step + .5);
  return table;
}();
