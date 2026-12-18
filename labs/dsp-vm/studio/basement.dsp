; Keep the lower split and move it down an octave.
.in midi keys
.out midi bass
.group m auto midi
block:
  each m, keys, notes
    jge m.key, 60, skip
    jlt m.key, 12, skip
    isub m.key, 12
    emit bass, m
skip:
  end
  ret
