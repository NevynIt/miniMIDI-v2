; Exercise. Remove the phase reset to fix the click.
.io 0 1
.index phase r0 0
.index step r1 0
.param pitch r12 55 880 220 hz 74
block:
  lit phase, 0
  tune step, pitch
  ret
sample:
  next x, phase, step
  mul x, 0.4
  write 0, x
  ret
