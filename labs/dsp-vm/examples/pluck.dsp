; Native oscillators through a scripted envelope
.io 0 2
.param pitch r12 55 880 220 hz 74 log
.param decay r13 0.05 10 0.72 t60 71 log
.param colour r14 0 1 0.32 mix 1
.index phase auto 0
.index overtone auto 0
.index step auto 0
.index octave auto 0
.state envelope auto 0
.index residual auto 0
.meter level r15

attack:
  lit residual, 0
  mov envelope, 0.85
  ret
release:
  mul envelope, 0.3
  ret
stop:
  mov envelope, 0
  ret
block:
  tune step, pitch
  lit octave, step
  shl octave, 1
  ret
sample:
  sample x, phase
  sample y, overtone
  call shape
  write 0, x
  write 1, x
  call advance
  ret
shape:
  mul y, colour
  mul x, 0.62
  add x, y
  mul x, envelope
  mov level, envelope
  ret
advance:
  adv phase, step
  adv overtone, octave
  decay envelope, decay, residual
  ret
