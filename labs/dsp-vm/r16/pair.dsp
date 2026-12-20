; The compiler and the accelerated chain see exactly these three instructions.
.io 0 1
.group pair r0 fm2
sample:
  native fm2, x, pair
  write 0, x
  ret
