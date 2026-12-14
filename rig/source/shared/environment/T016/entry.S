.syntax unified
.cpu cortex-m0plus
.thumb
.section .reset, "ax", %progbits
.global _entry_point
.type _entry_point, %function
.thumb_func
_entry_point:
    cpsid i
    ldr r0, =0x20001000
    msr msp, r0
    movs r0, #0
    msr control, r0
    isb
    bl t016_enter_bootsel
1:  b 1b
.size _entry_point, .-_entry_point
