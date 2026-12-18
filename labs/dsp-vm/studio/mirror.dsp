; Mirror around middle C. A rising line falls by equal intervals.
.in midi keys
.out midi reply
.group m auto midi
block:
  each m, keys, notes
    jge m.key, 121, skip
    lit x, 120
    isub x, m.key
    lit m.key, x
    emit reply, m
skip:
  end
  ret
