; Metallic voice modulation
.io 1 2
.param carrier r12 20 640 86 hz 74 log
.index phase r1 0
.index step r2 0
block:
  tune step, carrier
  ret
sample:
  read x, 0
  next y, phase, step
  native ring, x, y
  write 0, x
  write 1, x
  ret
