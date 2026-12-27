.syntax unified
.thumb
.section .cycle,"ax"
.global SELF
.thumb_func
SELF:
 bx lr
 .balign 4
 .word PEER
