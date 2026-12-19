; Run the same scripted oscillator twice with two register ranges
.io 0 2
.param bass r12 55 440 110 hz 74 log
.param lead r13 110 880 330 hz 71 log
.param level r14 0 1 0.45 gain 1
.index phase_a r0 0
.index step_a r1 0
.index phase_b r2 0
.index step_b r3 0
block:
  tune step_a, bass
  tune step_b, lead
  ret
sample:
  sel i0, phase_a
  call oscillator
  write 0, x
  sel i0, phase_b
  call oscillator
  write 1, x
  ret

; I0 points to a phase followed by its increment
oscillator:
  lkp_arr i0, 0
  lit y, out
  lkp_arr i0, 1
  next x, y, out
  lit out, y
  store i0, 0
  mul x, level
  ret
