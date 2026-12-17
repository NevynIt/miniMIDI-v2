; Echo uses a private circular buffer and a moving index
.io 1 2
.buffer history b0 9600
.index cursor r1 0
.param feedback r12 0 1 0.62 ratio 74
.param blend r13 0 1 0.6 mix 1
.meter peak r14
block:
  sel i0, history
  ret
sample:
  read x, 0
  lkp_arr i0, cursor
  mov y, out
  mul out, feedback
  add out, x
  clip out
  store i0, cursor
  inc cursor
  wrap cursor, 9600
  mul y, blend
  add x, y
  mov peak, x
  abs peak
  write 0, x
  write 1, x
  ret
