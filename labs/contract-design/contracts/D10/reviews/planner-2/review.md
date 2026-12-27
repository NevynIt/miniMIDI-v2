# D10 planner review 2

**Approve.** All three predecessor handoffs trace to b350d55a2446a46ff994912aef7ccf63e755eaa6. The header matches that draft byte for byte. The refined guide resolves both pass-one issues without adding variants, runtime fields or a second activation API.

## 1. Independent extension

The [client](client.cpp) mixes an earlier provider with a later group containing two instances of one context module. Each instance needs the provider during setup and its sibling's prepared state during connection. The last connection deliberately fails once. Slot retires rows 3 and 2, leaving provider 1 ready until the caller stops it. Restaging both residences succeeds. Normal reverse retirement also records 321. No code runs from the byte buffers. The hooks use separate host objects.

## 2. Remove the examples

Isolated header and client passed with GCC 12.2 on x86-64. D03R pulls D02 and D01. D04R, D06 and optional D09 impose planning obligations outside the include chain. Run from repository root with this review checked out.

```sh
set -e
t=$(mktemp -d)
p=labs/contract-design/contracts
extract() {
  mkdir -p "$t/$2"
  git show "$1:$p/$2/contract.hpp" >"$t/$2/contract.hpp"
}
extract 1849d20afadfa6b5a44754b4488567036c44d024 D01/final
extract 29dfd601b3bfb0fe36403539b1da50f6165921b1 D02/final
extract cdcf44caa919773c02e4480f445d1b9b5e8014ed D03R/final
extract a7d9919d4dbffd84d6c0d59e0f9a08221f76b871 D10/v2
flags="-std=c++17 -Wall -Wextra -Werror -O2 -I$t"
echo '#include "D10/v2/contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
for mode in '' -fsanitize=undefined; do
  c++ $flags $mode "$p/D10/reviews/planner-2/client.cpp" -o "$t/test"
  UBSAN_OPTIONS=halt_on_error=1 "$t/test"
done
```

Expected and observed per mode, exit zero

```text
rollback=321 retire=321 slots=48 rows=120
```

## 3. Coverage

Executed catalogue ordering, reservation checks, staging and stopped recovery. By inspection, M85–M87 own manifest projection, verified ELF relocation and placement, and group admission. D03R mutable views expire after each invocation. D08 selects applied routes. Preserve shared code and asset generations until all users retire. Charge linked helpers and SRAM closure against D04R and D06 evidence. Lua remains optional and unqualified for live use.

Tracks sustained voices and Rhythm flips and choke need independent contexts through frame 31→0 and scene cuts. Neither profile needs a package tag. Keep unknown data outside executable images and require D11 loss reporting before restricted export. V08 replay, physical loading, instruction visibility and target timing remain open.

## 4. Planner uniformity

The same catalogue check accepts provider before consumer and rejects the reversed order at compile time. The guide now encodes an init-only import with JSON null, a real export name and schema, and neededAtInit true. The probe tests the projected edge. Raw manifest verification remains offline.

For both direct and context bindings, assign each instance once. Prepare reads only earlier rows or groups. Connect may read any prepared row of its own group or an earlier group. The mutual peers therefore share one residence. Reject a split or unknown dependency set before retirement if safe grouping cannot be proven. Pure address cycles remain legal. The guide explicitly assigns this proof to the planner. Neither check nor fits inspects hook dependencies. Pin all storage through reverse cleanup and publish only after global success.

## 5. Unused cost

Fixed builds can omit the loader. Two slots and three rows cost 168 host bytes excluding states, setup, payload and stacks. The 128 and 2049 byte residences reserve three 2048-byte units together and stage 2177 bytes per attempt. Separately allocated state uses 64-byte cells after alignment. Each attempt invokes three prepares, two connects and three stops. Group proof adds no playback lookup or graph scan. Host sizes give no MCU cycle guarantee.
