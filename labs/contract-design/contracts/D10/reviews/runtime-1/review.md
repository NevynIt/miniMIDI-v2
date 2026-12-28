# D10 runtime pass 1 — approve

No material API gap found. I followed 93 predecessor commits. D03R and its D02/D01 chain are the code dependencies. D04R, D06 and D09 supply integration constraints.

## 1. Independent extension — pass

Two modules import each other. Only one import requires prior initialization. The proposed order passed and reversal failed at compile-time evaluation. A 2048-byte reservation ending at UINT32_MAX rejected 2049 resident bytes before mutation. A valid 65-byte residence copied two bytes and cleared the tail while leaving byte 65 at 99.

Three contexts shared hooks. The second connection failed after all three prepares. Reverse cleanup included the third, still unconnected row, producing 321. The slot then staged a separate library plan with zero instances, refused overwrite while active and stopped successfully. This models target addresses with host storage. It never executes payload bytes.

## 2. Remove the examples — pass

The isolated tree contained only pinned headers. Public structures, C hooks and Slot covered the checks without an ELF parser, scheduler or demo. The README correctly leaves trusted plan verification, disjoint mapping and object construction with the installer. Preserve descriptor rows and all hook targets through reverse stop.

## 3. Coverage — pass within scope

Executed dependency, capacity, staging and activation checks. By inspection of v1 analysis and acceptance

* P01–18 share immutable code and tables with independent state. P19–20 and L01–08 require exact reachable imports and helper closure. R252's unknown-call gaps preclude inferring bounds from symbol counts. R267 link comparisons are draft evidence only. I did not repeat the offline linker fixture.
* P21–24 and HAL require retirement of capture, storage, network and DMA users before replacement. E01/E09 own stopped installation and recovery. T01–05 own schema, placement, relocation and image verification. R236/R255 support preflight before activation. Reject unsupported relocations, unexpected veneers and unpriced helpers.
* D08 surfaces resolve mutable routes once per boundary. D09 script work remains offline absent qualification. Preserve Tracks polyphony and sustained notes, Rhythm flips and choke, frame 31/0 ordering and automation across target replay. A stopped replacement must reconcile outstanding notes before retiring old code.

## 4. Planner uniformity — pass

Direct and context bindings use the same target, symbol, schema and initialization checks. Keep link cycles distinct from initialization order and prove execution recursion bounded separately. Bind plan identity to the exact binary, entry offsets, permissions, binding models and placement. Verify all reservations before writing. A 65-byte image consumes one 2 KiB unit. Independently aligned arena objects use 64-byte cells. A machine match alone cannot certify memory or timing.

For this failed activation budget three row checks, three prepares, one non-null connect and three stops. Include provider cleanup and cache visibility barriers outside playback. Secure quiescence across cores, IRQs and devices before replacement. A failed overwritten installation requires explicit recovery. No Slot lookup belongs in PB. Charge each actual direct or indirect call, helper, port resolution and stack to the D06 schedule with D04R evidence and internal SRAM closure.

## 5. Unused cost — pass

Arm GCC 12.2.1 M0+ -Os relocatable bytes, excluding main and fixture hooks

| Build | text | data | BSS | price body |
|---|---:|---:|---:|---:|
| Allocation arithmetic only | 20 | 0 | 0 | 12 |
| Add activation | 270 | 0 | 12 | 12 |
| Activation with -fno-exceptions | 222 | 0 | 12 | 12 |

Compile-time catalogue checks emitted no tables in these objects. Both activation variants emitted a 172-byte start and 38-byte release. Host Slot and Instance measured 24 and 40 bytes. Budget pinned rows separately. The default activation object references __gxx_personality_v0 despite nonthrowing provider requirements. The no-exceptions build removed that reference and reduced reported text by 48 bytes. Prefer the latter for a compatible exception-free loader profile and audit the linked result. No ABI change needed. This comparison excludes staging, provider bodies and runtime dependencies.

## Local reproduction

From repository root, GCC 12.2.0 host. Expected and observed exit zero with

```text
retired=321 padding=99 sizes=24/40
```

```sh
t=$(mktemp -d)
c=labs/contract-design/contracts
src=$c/D10/reviews/runtime-1/client.cpp
for pair in D01:1849d20afadfa6b5a44754b4488567036c44d024 D02:29dfd601b3bfb0fe36403539b1da50f6165921b1 D03R:cdcf44caa919773c02e4480f445d1b9b5e8014ed; do
  d=${pair%:*}/final
  mkdir -p "$t/$d"
  git show "${pair#*:}:$c/$d/contract.hpp" > "$t/$d/contract.hpp"
done
mkdir -p "$t/D10/v1"
git show b350d55a2446a46ff994912aef7ccf63e755eaa6:$c/D10/v1/contract.hpp > "$t/D10/v1/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$t/D10/v1"
c++ $flags "$src" -o "$t/client" && "$t/client"
for mode in direct loader no; do
  opt=
  if [ "$mode" != direct ]; then opt=-DLOADER; fi
  if [ "$mode" = no ]; then opt="$opt -fno-exceptions"; fi
  arm-none-eabi-g++ $flags -mcpu=cortex-m0plus -mthumb -Os -DOBJECT $opt -c "$src" -o "$t/$mode.o"
  arm-none-eabi-size "$t/$mode.o"
  arm-none-eabi-nm -SC "$t/$mode.o"
done
```

Repeat order, placement and cleanup checks on independent PC/WASM, Pi, mobile and RP2040/RP2350 builds. No hardware execution, relocation or timing qualification.
