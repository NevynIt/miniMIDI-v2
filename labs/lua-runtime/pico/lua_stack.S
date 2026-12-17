// ARMv6-M, privileged thread mode. The normal caller and IRQs use MSP.
// All Lua code and protected calls run on the leased PSP until we return.
// Signature: bool call_lua(void *top, bool (*invoke)(void *), void *context)
.syntax unified
.cpu cortex-m0plus
.thumb
.section .text.call_lua,"ax"
.global call_lua
.type call_lua,%function
.thumb_func
call_lua:
    push {r4, lr}
    mrs r4, control
    msr psp, r0
    movs r0, #2
    msr control, r0
    isb
    mov r0, r2
    blx r1
    msr control, r4
    isb
    pop {r4, pc}
.size call_lua, .-call_lua
