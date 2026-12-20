; The two tap outputs report what this sample actually used.
.in audio glass
.in audio cutoff
.in audio amplitude
.out audio filtered
.out audio filter_read
.out audio gain_read
.group tone auto pole
.group second auto pole
sample:
  read tone.amount, cutoff
  mov second.amount, tone.amount
  read x, glass
  native pole, x, tone
  native pole, x, second
  read y, amplitude
  native ring, x, y
  write filtered, x
  write filter_read, tone.amount
  write gain_read, y
  ret
