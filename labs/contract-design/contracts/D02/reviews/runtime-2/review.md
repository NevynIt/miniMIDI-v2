# D02 runtime review · pass 2

**Approve** refinement 31ab6d399ca225104d53f08119a983a84c0dc913. Both first reviews trace to draft ba611d6f0599183ee632da5f083e55439eab5556 under D01-final 52edc411c59def4a91b763007897953d77e2560d. The revised header and worked cases resolve all three material runtime findings with two aggregates, six fields and no service API.

## Resolution

1. **Timed backlog.** A delayed release at frame 63 precedes a retrigger at 64 only if the latter admits that delay. Otherwise reject. The header requires FIFO, priority ties and offsets together, including prior deposits. A writer may concatenate ordered prefixes or merge retained sources once. Permanent residual service of 15 cannot drain a 16-event head. The admission proof also covers releases behind it, avoiding retry loops.
2. **Source loss.** Close admission and suppress revocable attacks through future slots and queues. An irrevocable DMA attack must precede cleanup at its surviving sink. D01 protects storage until retirement. Separate routes preserve the unrelated C4, with Panic for lost isolation. Budget scans, release expansion and service gaps through the last sink. For 129 independent messages, three services at 47 places or 33 at four assume guaranteed residual capacity. Neither gives a physical silence deadline.
3. **Group ownership.** The producer preflights coupled outputs, offset space and release obligations before changing state. With 15 and zero places a split needing one on each refuses both and retains input and mapping. Across a published prefix require guaranteed service or reserve the whole window when atomicity matters. This avoids subgroup tags, inferred boundaries and rollback copies.

## Work and placement

Source estimates only. Eight slots cost 1536 bytes plus 384 rounded bytes for unrestricted timing. Count-only recycle and borrowed prefixes preserve the direct path. Each chord reader still visits ten records while avoiding a 40-byte branch copy. A sorted 32+15 merge takes at most 46 head comparisons and 47 event writes plus timed offsets. Charge separate validation, expansion counting, emission, retention and consumer work. Reject strict excess offline. Keep PB code, helpers, working windows, queues and obligation state in internal SRAM.

Bound raw ingress even when every packet fails validation. Count publication requires D01 ordering and retirement across readers. Byte service snapshots peer progress per contiguous grant, reserves pending spans and shares one quota across at most two submissions per cursor. Charge both completions, IRQ and deferred work, barriers and cache maintenance. Stop on a short first transfer. Quiesce before reusing a detached session. No per-byte polling or wait for DMA is required.

## Evidence and limits

Unmodified pinned examples passed GCC 12.2.0 with `c++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only examples.cpp`. Independent host enumeration checked 174,480 TX cases for a 64-byte ring across every start, occupancy, quota 0–8 and first-span acceptance. With a full second span when permitted, accepted indices always matched the ordered prefix. The detach assertions illustrate expected outcomes only.

Carry coupled refusal, reverse ties, future deposits, delayed release, starvation, queued and granted detach with unrelated C4, stale generation and partial wrap into V03 replay on Linux/Pi, browser, RP2040 and RP2350 Arm/Hazard3. Require matching actions or explicit refusal/fault without stale attacks or premature reuse. Linked cost, target fit, IRQ latency and physical transport remain unqualified.
