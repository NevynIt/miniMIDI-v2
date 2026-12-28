# D12 runtime pass 2 — approve

I traced 115 predecessor commits. The header matches draft 4cdc1ff557683dd81ec6d9d13ed9358a1cf18b58 byte for byte. The guide now resolves cross-lane identity during preparation and requires a bound on all arrival attempts. No material runtime issue remains within those assumptions.

## 1. Independent extension — pass

One synthetic worker started at frame 320. Two channels shared its ticket, source block 10 and effective block 12. Channel 7 fed subscribers with different depths. Both rejected or accepted packets according to their own windows. The one-slot subscriber needed a retry after closing block 11. The two-slot subscriber accepted immediately, rejected a duplicate and then rejected a late arrival without advancing its peer. Both delivered 4. Channel 8 delivered 5. Wrong-channel packets failed before occupying either destination. This ran for one and 64 bytes. The earlier probe also reproduced generation recovery and terminal closure.

## 2. Remove examples — pass

The new client uses the public D12 header, D01 and standard I/O alone. Worker acknowledgements are simulated. The adapter owns physical path validation and retains an early packet for bounded retry. Keep each receiver serialized. Isolation cannot revoke copied grants. Withdraw affected routes and discard pending data at the cut, quiesce IRQ, DMA and readers, then retire D10 groups in reverse before reusing storage.

## 3. Coverage — pass within scope

By inspection of the pinned inventory and guide, E06 and transport HAL combine copied regions with D05 retirement. E01/E05/E09 own bootstrap, verified staging and selection. P01–07 preserve D02 equal-offset order and D01 history. P08–18 compose private D03R voice state and D07 pins. P19–24 and callable providers need inclusive helper bounds and complete D08 versions. T tools own combined map and deployment validation.

V08 must still compare Tracks independent chords and Rhythm flips, retriggers and choke across frame 31/0 after lead compensation. Release uncertain voices locally before fresh attacks. Preserve original assets and opaque fields through D11 export review. The R280 reduced lane and R283 simulated outage in draft analysis cannot qualify autonomous SWD, full-width transport or deadlines.

## 4. Planner uniformity — pass

The same mask and route rules covered both widths. Availability 3 fits the two positions and 1 fails. The executions are separate width trials. At a shared decoder group all selectable routes by ticket and channel. Allow only equivalent copies of one stream. Reject conflicting sources before deployment. Identical logical fields cannot expose wrong-lane traffic to receive, so verify physical provenance before merging. This closes the alias through a plan invariant without a per-packet registry.

A one-slot receiver cannot admit a target one ahead without retention. Budget retries or increase depth. Independently prove latest delivery within 64 frames here. A diagnostic 64-byte payload plus 36 header bytes exceeds one 16-bit position per block. Verify actual packing, guards, service rotation, FIFO, publication and maintenance reservations in D06/D11. Bound malformed and repeated traffic too.

## 5. Unused cost — pass

For channel 7, one successful send plus two receives and two successful takes copy 5N payload bytes, 320 at N=64. Each priming gap clears N more. The second subscriber adds 128 payload bytes of steady transfer per block. Prefer take into free local storage. No endpoint is required for local-only routes. The second slot adds 64 host bytes at width 64 and fits existing padding at width one.

Rebuilding the pinned first probe on Arm GCC 12.2.1 reproduced Cortex-M0+ relocatable text/data/BSS bytes of 2/0/0 for identity only, 548/4/64 and 596/4/312 for four-slot receivers of widths 3 and 64. These include global initialization. Construct during stopped setup. Both 64-byte paths call Route::valid. Successful copying calls memcpy and gap clearing calls memset. Retain invalid-route refusal and audit linked helpers for SRAM placement and timing. Objects exclude linked helpers, HAL and stack. No physical timing claim.

## Reproduction

Expected and observed per client in both plain and UBSan runs on the 64-bit host, exit 0

```text
N=1 fanout=4,4 separate=5 rx=56/56 packet=48
N=64 fanout=4,4 separate=5 rx=120/184 packet=104
3/2 rx=56 tx=48 packet=48 gap,7,9,closed
64/4 rx=312 tx=48 packet=104 gap,7,9,closed
```

```sh
set -e
t=$(mktemp -d)
c=labs/contract-design/contracts
client=$c/D12/reviews/runtime-2/client.cpp
mkdir -p $t/D01/final $t/D12/v2
git show 1849d20afadfa6b5a44754b4488567036c44d024:$c/D01/final/contract.hpp >$t/D01/final/contract.hpp
git show 70b75eeac448d32d28d97efc2cfab1c1996a0823:$c/D12/v2/contract.hpp >$t/D12/v2/contract.hpp
git show e27a70291b3c8f2dd5bce9d23b68ce23bbfd87d2:$c/D12/reviews/runtime-1/client.cpp >$t/first.cpp
flags="-std=c++17 -Wall -Wextra -Werror -I$t/D12/v2"
for src in $client $t/first.cpp; do
  for opt in '' '-fsanitize=undefined -fno-sanitize-recover=all'; do
    c++ $flags $opt $src -o $t/client
    $t/client
  done
done
for opt in EMPTY WIDTH=3 WIDTH=64; do
  arm-none-eabi-g++ $flags -mcpu=cortex-m0plus -mthumb -Os -fno-exceptions -D$opt -c $t/first.cpp -o $t/test.o
  arm-none-eabi-size $t/test.o
done
arm-none-eabi-objdump -drC $t/test.o | grep R_ARM_THM_CALL
```
