; The two tap outputs report what this sample actually used.
.in audio glass
.in audio cutoff
.in audio amplitude
.out audio filtered
.out audio filter_read
.out audio gain_read
.group tone auto pole
.group second auto pole
.index quiet auto 0
sample:
  read tone.amount, cutoff
  mov second.amount, tone.amount
  read x, glass
  ; Two rounded poles can stick a few counts from zero. At the minimum
  ; coefficient, the ideal response is below 1 LSB after 512 silent inputs.
  ; Clear that residue once. Room and echo have independent histories.
  jnz x, active
  jz quiet, process
  dec quiet
  jnz quiet, process
  mov tone.memory, 0
  mov second.memory, 0
  jmp process
active:
  lit quiet, 512
process:
  native pole, x, tone
  native pole, x, second
  read y, amplitude
  native ring, x, y
  write filtered, x
  write filter_read, tone.amount
  write gain_read, y
  ret
