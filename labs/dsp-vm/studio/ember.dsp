; Ember. Push into a pair of clippers, then soften the edge.
.in audio send
.out audio wet
.param heat auto 0 1 0.72 ratio 74
.param tone auto 0 1 0.37 ratio 71
.param level auto 0 1 0.63 ratio 7
.group silk auto pole
block:
  mov silk.amount, tone
  ret
sample:
  read x, 0
  native drive, x, heat
  native drive, x, heat
  native pole, x, silk
  mul x, level
  write 0, x
  ret
