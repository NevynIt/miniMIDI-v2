.syntax unified
.thumb
.global start, finish
.thumb_func
start:
 ldr r4,=0xe000e018
 ldr r6,=result
 movs r7,#64
again:
 movs r0,#1
 movs r1,#3
 ldr r2,=scratch
.macro begin
 ldr r5,[r4]
.endm
.macro end
 ldr r3,[r4]
 subs r5,r5,r3
 lsls r5,#8
 lsrs r5,#8
 stmia r6!,{r5}
.endm
 begin
 end
 begin
.rept 32
 adds r0,r0,r1
 eors r0,r1
.endr
 end
 begin
.rept 32
 cmp r0,r0
 beq 1f
 nop
1:
.endr
 end
 begin
.rept 32
 str r0,[r2]
 ldr r0,[r2]
.endr
 end
 begin
.rept 16
 bl helper
.endr
 end
 ldr r0,=state
 movs r3,#0
 ldr r1,=blocks213
 str r3,[r1]
 str r3,[r0]
 ldr r1,=level
 str r1,[r0,#4]
 movs r1,#gate
 str r1,[r0,#8]
 ldr r1,=block
 ldr r2,=table
 ldr r3,=entry
 begin
 blx r3
 end
 cmp r0,#32
 bne bad
 subs r7,#1
 beq finish
 b again
finish:
 bkpt #0
bad:
 bkpt #1
helper:
 adds r0,#1
 eors r0,r1
 bx lr
.ltorg
