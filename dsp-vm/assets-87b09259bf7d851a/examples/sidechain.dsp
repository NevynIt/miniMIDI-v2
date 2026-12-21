; Channel 1 ducks channel 0. Feed distinct stereo signals.
.io 2 1
.param depth r12 0 1 0.95 mix 74
.state follower auto 0
sample:
  read y, 1
  abs y
  sub y, follower
  mul y, 0.02
  add follower, y
  mov x, follower
  mul x, depth
  mov y, 1
  sub y, x
  read x, 0
  mul x, y
  write 0, x
  ret
