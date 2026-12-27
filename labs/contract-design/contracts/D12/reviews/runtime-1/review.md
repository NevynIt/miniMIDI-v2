# D12 runtime pass 1 — approve

No material API gap found. I followed 111 pinned predecessor commits. Only D01 enters the translation unit.

## 1. Independent extension — pass

I combined an abandoned partial load with out-of-order delivery at the final representable blocks. Worker refused premature readiness. Reselecting the same plan in the same epoch rejected the old write and packet. The sender refused a target beyond last_block without damaging the earlier packet. Both subscriptions closed a priming gap to zero, delivered 7 then 9 and refused further work without wrapping or changing output. This exercises logical recovery with synthetic acknowledgements. Actual writes, withdrawal and identity verification belong to the controller.

## 2. Remove examples — pass

The isolated client uses only the public header, pinned D01 and standard I/O. Worker takes the start frame while transport calls take absolute blocks. The distinct units are documented. Use one serialized owner per endpoint. Isolation cannot revoke a copied Grant. Withdraw the lane, discard affected queued values at the cut, retire DMA, IRQ users and readers, then stop D10 groups in reverse before reuse. Recreate subscriptions for the new grant.

## 3. Coverage — pass within scope

By inspection of the pinned analysis inventory and guide, E06 and transport HAL compose complete copied intervals with D05 retirement. E01/E05/E09 own bootstrap, verified staging and selection. P01–07 need ordered D02 offsets and complete D01 history. P08–18 retain D03R voice state and D07 assets locally. P19–24 and libraries still need bounded helpers and whole-version D08 cuts. T tools and D11 must prove placement, wiring, topology, integrity and end-to-end admission.

For V08 compare Tracks chords and Rhythm flips, choke and stale releases across frame 31/0 after lead compensation. On uncertain ownership release locally and resume with fresh attacks. A cleared gap cannot stand in for an applied control bank. R283's scripted outage and R280's reduced-width 35-frame observation in analysis.md establish neither autonomous worker boot nor a transport bound. No physical or musical replay here.

## 4. Planner uniformity — pass

The same probe runs 3 bytes with two slots and 64 bytes with four. Disjoint masks 1 and 6 fit availability 7 and fail availability 3. These are separate endpoint tests. Masks alone cannot certify wire capacity. With lead two the final packet arrived two positions ahead. Two slots refused it until the gap closed and the owner retried. Four accepted immediately and rejected the retry as duplicate. For guaranteed immediate acceptance choose four or prove a tighter arrival window.

At 48 kHz a two-block lead allows 64 frames total. A 36-byte diagnostic header plus 64 payload bytes exceeds one 16-bit position by 36 bytes per block. Prove framing, guard, service rotation, FIFO, publication and contention separately. Reserve maintenance traffic explicitly. Keep unrelated clocks advancing without waiting for acknowledgements.

## 5. Unused cost — pass

Arm GCC 12.2.1 Cortex-M0+ relocatable bytes with four slots in both enabled builds

| Probe | text | data | BSS |
|---|---:|---:|---:|
| Identity only | 2 | 0 | 0 |
| Receive and take, 3 bytes | 548 | 4 | 64 |
| Receive and take, 64 bytes | 596 | 4 | 312 |

The global receiver adds startup work. Construct during stopped setup. For 64 bytes the ingest and close wrappers occupy 288 and 124 bytes. Both call the same 68-byte Route::valid. Ingest and successful take call memcpy, gap calls memset. Verify linked helper bounds and SRAM placement including failure paths. These sizes exclude linked helpers, sender, HAL and stack. Consider checking immutable route validity once during preparation if measured cuts need it, preserving invalid-route refusal.

A successful send, receive and take move 192 payload bytes in total for one 64-byte subscriber before metadata or HAL work. Each extra subscriber adds 128 bytes across receive and take. Take directly into an available local view to avoid another copy. Local-only routes need no endpoints. Bound arrivals including duplicates per service period. Constant work per rejection cannot bound an unlimited burst.

## Reproduce

Expected and observed twice, plain and UBSan, exit 0 on the 64-bit host

```text
3/2 rx=56 tx=48 packet=48 gap,7,9,closed
64/4 rx=312 tx=48 packet=104 gap,7,9,closed
```

```sh
set -e
t=$(mktemp -d)
c=labs/contract-design/contracts
src=$c/D12/reviews/runtime-1/client.cpp
mkdir -p $t/D01/final $t/D12/v1
git show 1849d20afadfa6b5a44754b4488567036c44d024:$c/D01/final/contract.hpp >$t/D01/final/contract.hpp
git show 4cdc1ff557683dd81ec6d9d13ed9358a1cf18b58:$c/D12/v1/contract.hpp >$t/D12/v1/contract.hpp
flags="-std=c++17 -Wall -Wextra -Werror -I$t/D12/v1"
for opt in '' '-fsanitize=undefined -fno-sanitize-recover=all'; do
  c++ $flags $opt $src -o $t/client
  $t/client
done
for opt in EMPTY WIDTH=3 WIDTH=64; do
  arm-none-eabi-g++ $flags -mcpu=cortex-m0plus -mthumb -Os -fno-exceptions -D$opt -c $src -o $t/test.o
  arm-none-eabi-size $t/test.o
  arm-none-eabi-nm -SC $t/test.o
done
arm-none-eabi-objdump -drC $t/test.o | grep R_ARM_THM_CALL
```
