.io 0 1                         ; Generate sound with no input and one output channel.
.param pitch r12 55 880 220 hz 74 log ; CC74 sets pitch from 55 to 880 Hz. The default is 220 Hz.
.index phase r0 0               ; R0 remembers the position in the sine wave between samples.
.index step r1 0                ; R1 holds the distance to advance on each sample.

block:                          ; The VM enters here once before processing a block of frames.
  tune step, pitch              ; Convert the pitch in R12 to a phase increment in R1.
  ret                           ; Return to the scheduler. Execution resumes at sample for each frame.

sample:                         ; Run the following four instructions once per audio frame.
  next x, phase, step           ; Read the sine at R0 into X, then advance R0 by R1.
  mul x, 0.2                    ; Replace X with one fifth of its value to leave headroom.
  write 0, x                    ; Send X to channel zero at the current frame.
  ret                           ; Finish this frame. R0 and R1 survive until the next one.
