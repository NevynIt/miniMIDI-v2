.syntax unified
.thumb
.section .port,"ax"
.global port234
.thumb_func
port234:
 push {r4,r5,r6,lr}
 mov r4,r0
#ifdef DIRECT
 ldr r5, .Ldest
#else
 ldr r5,[r2]
#endif
 bl pulse213
 cmp r0,#32
 bne .Ldone
 adds r4,#12
 movs r6,#32
.Lcopy:
 ldmia r4!,{r3}
 stmia r5!,{r3}
 subs r6,#1
 bne .Lcopy
.Ldone:
 pop {r4,r5,r6,pc}
#ifdef DIRECT
 .balign 4
.Ldest: .word sink234
#endif
