; Air. Subtract the lows and brighten a parallel return.
.in audio send
.out audio wet
.param heat auto 0 1 0.58 ratio 74
.param cut auto 0 1 0.11 ratio 71
.param level auto 0 1 0.8 ratio 7
.group bass auto pole
block:
  mov bass.amount, cut
  ret
sample:
  read x, 0
  mov y, x
  native pole, x, bass
  sub y, x
  mov x, y
  native drive, x, heat
  mul x, level
  write 0, x
  ret
