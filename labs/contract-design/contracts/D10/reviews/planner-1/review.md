# D10 planner review 1

**Changes requested.** Define the offline activation rule across residences before installation. The existing Slot operations suffice for grouped activation. Keep them unchanged.

## 1. Independent extension

[Probe](client.cpp) uses two sets of C hooks with direct and context bindings. Each prepare marks only its own state ready. Each connect requires its peer prepared and ignores peer connection status. Both stops are local. Mutual link imports pass check and removing one module produces missing. Both 2048-byte images stage successfully. Whichever slot activates first returns connect and unwinds its state. Both orders leave neither ready. A replacement plan with both rows in one activation succeeds and stops cleanly. The 2049-byte replacement rejects a 4095-byte reservation and accepts 4096, clearing the old second prefix at offset 2048.

These are synthetic trusted placements with host objects outside the destination. They exercise lifecycle and byte installation only. No binary was executed from RAM.

## 2. Remove the examples

Isolated header and client passed on GCC 12.2 x86-64. D03R brings D02 and D01. D04R, D06 and optional D09 provide planning constraints without extra includes. From repository root with this review checked out run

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
extract b350d55a2446a46ff994912aef7ccf63e755eaa6 D10/v1
flags="-std=c++17 -Wall -Wextra -Werror -O2 -I$t"
echo '#include "D10/v1/contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
for mode in '' -fsanitize=undefined; do
  c++ $flags $mode "$p/D10/reviews/planner-1/client.cpp" -o "$t/test"
  UBSAN_OPTIONS=halt_on_error=1 "$t/test"
done
```

Expected and observed per mode, exit zero

```text
split=connect,connect joined=ok slot=24 row=40 state=16
```

## 3. Coverage

Executed M86/M87 catalogue, placement and stopped lifecycle checks. By inspection, M85 must normalize catalogue IDs and M86 must verify ELF sections, relocations, helper closure, ABI and independently approved bytes. Keep shared code pinned through last use, mutable D03R contexts independent and route views borrowed per block. D04R inclusive costs and D06 schedule identity must match the linked SRAM closure. Lua remains optional and unqualified for live use.

Tracks sustained voices and Rhythm flips and choke need independent state and retirement across cuts. Preserve frame 31→0 ordering in prepared playback. Keep original bytes and unknown fields outside executable storage. D11 owns restricted export loss reports and consent. V08 replay, physical placement, cache visibility and cross-target execution remain open.

## 4. Planner uniformity

The guide allows separate residences and says to connect after all local state exists. Slot::activate immediately connects its own rows. Staging another slot only initializes bytes. Neither link closure nor neededAtInit describes which prepared peers a connect hook reads. Marking both edges neededAtInit rejects even the successful grouped case. A missed dependency can surface after overwriting the old image.

**Edit the prepared image and replacement sections.** Require the verified plan to assign every instance to exactly one activation group and prove all peer preparations precede each connect. Keep mutually dependent rows in one activation, conservatively grouping connected peers when finer evidence is absent. Across groups require earlier providers or reject before retirement. Allow pure link cycles without lifecycle dependencies. State how to pin all backing residences and unwind earlier successful groups in reverse order on failure. If groups must match residences, require co-placement or refuse the split layout. Add the split failure and grouped recovery to acceptance.

This protects both paired processing endpoints and mutually registered control services. The same rule works for direct and context bindings. No new runtime phase or per-block scan is needed. Also clarify how an init-only import encodes symbol when there is no undefined ELF name. The manifest table currently requires one.

## 5. Unused cost

Fixed resident builds can omit Slot. Here two slots and two rows use 128 host bytes versus 104 grouped, excluding two 16-byte states, metadata, stack and backing RAM. Both layouts reserve two 2 KiB units. Separate arena states each need one 64-byte cell if individually allocated. Stage writes each resident byte once. Activation validates rows, prepares each once and optionally connects once. Retirement is reverse linear. Group validation belongs offline. No package dispatch is needed during playback. Host sizes establish no MCU timing.
