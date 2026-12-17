; RBJ coefficients once per block with independent stereo histories
.io 2 2
.param cutoff r12 200 9600 1250 hz 74 log
.param resonance r13 0 1 0.707 q 71
.reserve left auto 4
.reserve right auto 4
.reserve coeffs r20 5
block:
  coeff coeffs, cutoff, resonance
  copy out0, in0
  copy out1, in1
  biquad out0, left, coeffs
  biquad out1, right, coeffs
  ret
