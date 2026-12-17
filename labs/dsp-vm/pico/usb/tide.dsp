; Glass Tide. Each of the six voices reads its own three instrument cells.
; The panel writes depth, harmonic ratio and release speed into shared B5.
.shared notes b3 18
.shared panel b5 3
.group pair auto fm2
.group amp auto vca
.index cell auto 0
setup:
  sel i0, notes
  sel i1, panel
  mov pair.op1.level, 0.18
  mov amp.rise, 0.003
  ret
attack:
  slot cell
  lkp_arr i0, cell
  note pair.op1.step, out
  lit pair.op2.step, pair.op1.step
  lkp_arr i1, 1
  jnz out, ratio
  lit out, 2
ratio:
  imul pair.op2.step, out
  inc cell
  lkp_arr i0, cell
  mov amp.target, out
  ret
release:
  mov amp.target, 0
  ret
stop:
  mov amp.gain, 0
  mov amp.target, 0
  ret
block:
  lkp_arr i1, 0
  mov pair.op2.level, out
  lkp_arr i1, 2
  mov amp.fall, out
  add amp.fall, 0.00004
  ret
sample:
  native fm2, x, pair
  native vca, x, amp
  write 0, x
  ret
postblock:
  jnz amp.gain, tail
  jnz amp.target, tail
  done
tail:
  ret
