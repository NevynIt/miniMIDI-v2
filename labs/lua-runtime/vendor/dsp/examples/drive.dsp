; Cascaded hard clipping
.io 1 1
.param amount r12 0 1 0.78 drive 74
sample:
  read x, 0
  call boost
  call boost
  mul x, 0.55
  write 0, x
  ret
boost:
  native drive, x, amount
  native drive, x, amount
  ret
