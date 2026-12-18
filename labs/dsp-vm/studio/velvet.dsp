; Velvet. Sweep the two poles independently.
.in audio send
.out audio wet
.param colour auto 0 1 0.14 ratio 74
.param tone auto 0 1 0.22 ratio 71
.param level auto 0 1 0.94 ratio 7
.group first auto pole
.group second auto pole
block:
  mov first.amount, colour
  mov second.amount, tone
  ret
sample:
  read x, 0
  native pole, x, first
  native pole, x, second
  mul x, level
  write 0, x
  ret
