; Scripted wavetable instrument, independent phase and modulation rates
.io 0 2
.table glass b0 0 0.45 0.25 1 0.2 -0.75 -0.2 -0.85
.param pitch r12 50 880 330 hz 74 log
.param speed r13 0.25 12 3 hz 1 log
.index phase auto 0
.index step auto 0
.index slow auto 0
.index delta auto 0
.state gate auto 0
attack:
  mov gate, 0.72
  ret
release:
stop:
  mov gate, 0
  ret
block:
  tune step, pitch
  tune delta, speed
  sel i0, glass
  ret
sample:
  interp i0, phase
  adv phase, step
  next y, slow, delta
  mul y, 0.35
  add y, 0.6
  mul out, y
  mul out, gate
  write 0, out
  write 1, out
  ret
