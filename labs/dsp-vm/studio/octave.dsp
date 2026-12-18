; Octave. Rectify the wave and remove its steady component.
.in audio send
.out audio wet
.param bend auto 0 1 0.95 ratio 74
.param cut auto 0 1 0.012 ratio 71
.param level auto 0 1 0.9 ratio 7
.group bass auto pole
block:
  mov bass.amount, cut
  ret
sample:
  read x, 0
  native fold, x, bend
  sub x, 1
  mov y, x
  native pole, x, bass
  sub y, x
  mov x, y
  mul x, level
  write 0, x
  ret
