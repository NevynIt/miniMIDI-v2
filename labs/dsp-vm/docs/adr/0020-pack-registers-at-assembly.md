# Pack each VM’s register bank during assembly

Registers belong to [one running VM](0007-patch-register-bank.md), so the assembler can assign consecutive slots without consulting the device or other patches. Emit [direct numbered operands](0006-direct-register-operands.md) and the required bank size so each instance needs only the space its program declares. This saves SRAM on every voice while keeping names available to the debugger.

## Consequences

- Two independent variables need two slots. An alias needs no additional slot. Two oscillators within the same VM can refer to the same variable. A second VM running the same program owns a separate bank.
- Declare each register group explicitly in assembly and pack the whole group in order. Bound indirect indexing to the group. The [Twins oscillator](../../examples/twins.dsp) finds its increment one slot after its phase. An envelope also reads adjacent state and parameter values. The assembly guide must show each group’s members, their order, and what the instruction reads and writes. Packing must preserve those relationships.
- A slot number belongs to a particular compiled layout. Control bindings and traces need the layout that produced their numbers. A MIDI CC can still reach several private banks.
- The [current VM](../../include/dsp/vm.hpp) reserves 64 general registers per instance. Dense operands alone save no memory until the storage follows the recorded bank size.
