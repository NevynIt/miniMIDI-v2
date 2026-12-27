.in audio mic
.out audio bus
.in midi keys
.out midi thru
.capacity 4
block:
 mcount r0
 jz r0, finish
 mload r1, 0
 from7 r10, r3
 emit thru, r1
 dec r0
 jz r0, finish
 mload r1, 1
 from7 r10, r3
 emit thru, r1
 dec r0
 jz r0, finish
 mload r1, 2
 from7 r10, r3
 emit thru, r1
 dec r0
 jz r0, finish
 mload r1, 3
 from7 r10, r3
 emit thru, r1
finish:
 ret
sample:
 read r11, mic
 mul r11, r10
 write bus, r11
 ret
