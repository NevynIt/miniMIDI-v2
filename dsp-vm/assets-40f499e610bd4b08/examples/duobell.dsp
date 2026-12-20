; Two operators through a compiled low-pass, with an assembly sub oscillator.
.group pair auto fm2
.group tone auto pole
.param pitch auto 55 880 220 hz 21 log
.param depth auto 0 1 0.38 ratio 74
.param colour auto 0 1 0.55 ratio 71
.index subphase auto 0
.index substep auto 0
block:
  tune pair.op1.step, pitch
  lit pair.op2.step, pair.op1.step
  imul pair.op2.step, 3
  lit substep, pair.op1.step
  shr substep, 1
  mov pair.op1.level, 0.5
  mov pair.op2.level, depth
  mov tone.amount, colour
  ret
sample:
  native fm2, x, pair
  next y, subphase, substep
  mul y, 0.14
  add x, y
  native pole, x, tone
  write 0, x
  ret
