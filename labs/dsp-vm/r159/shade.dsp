; VM one-pole insert. r0 is the per-instance history, r1 the knob.
.io 1 1
sample:
  read x, 0
  sub x, r0
  mul x, r1
  add r0, x
  write 0, r0
  ret
