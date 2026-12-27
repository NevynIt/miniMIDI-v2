# D04 review responses

Both first reviews approved draft 485e0c0fcf4e5dc0ccc188689c5f4d724c990eac. The [evidence matrix](../v1/analysis.md) and [dependency pins](README.md) carry forward. The changes preserve public signatures and owner semantics. Rebuild consumers of the private queue layout together.

## Planner 1 · 851476cea7b3db58be65424875685a74e123b7ae

1. **Asset preparation accepted.** Loads now documents one immutable generation, checked local indices and the lifetime beyond result consumption. The client checks that wide key 256 fails lookup while preserving the original clip. Resolve identities and validate before narrowing. Keeping that work in preparation avoids a catalog lookup and generation field per hit. Retain the PCM through stop and the last reader or transfer.
2. **Recovery accepted.** Added the cancellation sequence beside start and fail. Draining a full queued pool costs up to N starts of N inspections plus indexed failure and consumption. Keep shutdown outside PB. A refused D01 receive launch now exercises failed queue consumption, hidden storage and separate unsuccessful transfer completion. Only then does the slot return as silence. This preserves R215/R238 retirement without a second cancellation API.
3. **Handoff accepted.** Submit requires distinct storage per outstanding ticket. Poll changes its destination only on success. Use a fresh candidate for atHit because stale and all other errors clear it. Tests prefill scratch and verify stale clearing, pending preservation and malformed reply consumption. No runtime ownership registry.

Keep Trim, the full 256-choice selector domain, five internal phases and separate status meanings. A local value needs no remote revision. Coherent batches and remote actions remain above this interface. Admit both route alternatives and any note ownership obligations before play. An edit never manufactures releases. Capacity includes queued, active and unread results. Neither occupancy nor the serial lifetime establishes a deadline.

## Runtime 1 · 54de7a891d93d1d661805bcdb9ba493cda96cc49

1. **Dry path accepted.** One boundary lookup per block. The dry plan omits one stateless PB entry, one trim read, 32 scales and 64 output bytes. The wet plan remains the admission maximum. Each profile packs only the second block. Continuous output needs a pack per block. Keep persistent effects running according to their plan.
2. **Layout accepted after measurement.** Grouping the reply and sequence before the request and phase reduces padding for byte keys. There is no new runtime branch or planner variant. The table gives whole pool sizes in bytes from GCC -Os objects for x86-64 and both Arm builds. The transfer request is Track<Pcm,4,1>::Transfer<Pcm> with unsigned reply.

| Pool | x86-64 v1 → v2 | M0+ and M33 v1 → v2 |
|---|---:|---:|
| Loads, two slots | 72 → 56 | 44 → 36 |
| D01 transfer, one slot | 48 → 48 | 48 → 48 |
| Byte pair, two slots | 28 → 28 | 28 → 28 |
| Unsigned pair, two slots | 36 → 36 | 36 → 36 |

Price each specialization, alignment and live copies. Two owner tickets and two echoes add 48 bytes on Arm or 64 on x86-64. These are representative layouts, with no universal size guarantee.

3. **Hit copies accepted.** Poll directly into the candidate, validate successful replies and clear errors. A zero-length success retains the clip descriptor including any choke group. The runtime review client compiled with -Os showed the following atHit object body sizes excluding callees. Layout alone left these sizes unchanged.

| Target | v1 bytes | v2 bytes |
|---|---:|---:|
| x86-64 | 92 | 65 |
| Cortex-M0+ | 96 | 64 |
| Cortex-M33 | 74 | 48 |

Keep the FIFO searches for small N. One submission and one dispatch inspect at most 2N slots and copy a request into and out of the pool. Finish and successful consumption each copy one reply. No payload copies occur in Loads. Pre-reserve downstream capacity and budget publication in both directions. Bound burst size, worker delay and owner drain separately or plan an explicit fallback. The R269 turn count and R279 stalls preclude deriving a delivery guarantee from submission cost.

## Checks and limits

Ran the [documented client](README.md) with GCC 12.2.0 and again adding -O2 -fsanitize=undefined -fno-sanitize-recover=all. Both exited zero. Rebuilt both pinned first-review clients with the same strict C++17 warnings against v2, redirecting only the planner include. Observed

```text
route=1 full=1 late=1 tail=-1000/0 packed=0,24,252
failedReply=99 hidden=1 retired=0
late=1 absent=1 pool=56 ticket=16
hits=0/-6000/3000 packed=0090e8
```

From D04/v2 with Emscripten 3.1.64, Node 22.24.0 and Arm GCC 12.2.1

```sh
em++ -std=c++17 -Wall -Wextra -Werror -O2 examples.cpp -sENVIRONMENT=node -o demo.js
node demo.js
for cpu in cortex-m0plus cortex-m33
do
  arm-none-eabi-g++ -std=c++17 -mcpu=$cpu -mthumb -Os -fno-exceptions -fno-rtti -Wall -Wextra -Werror -c examples.cpp -o "$cpu.o"
  arm-none-eabi-nm -u "$cpu.o"
done
```

WASM matched native except for the final line, queue 36 ticket 12 clip 8 packed 96. Arm objects referenced memset and printf, also memcpy on M0+. Audit linked helpers, code, stack, active clips and scratch in SRAM. Add D03 preparation at cutoff, D01 rotation, synchronization, IRQ and bus interference where applicable. These are functional and object checks. No autonomous service, concurrent transport, physical timing or browser playback qualification.

Repeat saturation, FIFO, late and stale retirement across PC/WASM, Pi, mobile and both MCU families. V04/V07 must establish cadence, DMA visibility and retirement. V08 still needs R200 repeated and missing flips, sustained lane B, independent Tracks polyphony, choke, automation and compensated remote timing. The two synthetic profiles verify the shared readiness contract only.
