; Exercise. Inspect x, then replace jmp with jnz x, loop
.io 1 1
block:
  lit x, 4
loop:
  dec x
  jmp loop
  copy out0, in0
  ret
