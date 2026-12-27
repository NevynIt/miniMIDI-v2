# D04 runtime review · pass 2

**Approve** refinement 79e7eabf818b7355df3e9bf942fde19e356d337c. Both first reviews trace to draft 0583fbde3a13b8c92eaf299fa1d6474e680a0f02 with approved D01 and D03 inputs. Both material runtime findings are resolved. Five constants suffice without a common dispatch table, extra queue or scheduler job.

## Publication and failure

* The deferred rules now require exclusive aggregate capacity through final commit. A pair needing two cells refuses before mutation when only one is free. Even one required TX stays private through render success. A precommit fault exposes no grant. Cancellation after publication requires one retirement per grant. Providers must separately guarantee any required atomic external effects. If A completes before B, retain A privately through the join without collecting twice.
* Terminal collection delivers applicable progress, certainty and reason before slot release. The two-word write report distinguishes a 512-byte accepted prefix from unknown progress for a 2048-byte write. Neither proves durability or permits blind replay. Failed RX stays inaccessible. Invalid and pending preserve ownership. D01 orders request publication, completion after last device access and reuse after collection. Obsolete work keeps its drain owner.

## Work and bounds

The prepared scalar needs one scheduled store and one snapshot read. Two direct conversions read 128 bytes and write 256. The illustrative 328 cycles already include primitive work. Charge surviving calls, refusal and fallback paths, helpers and peak nested stack. Keep all MCU PB dependencies in internal SRAM. Charge route revision checks and coherent publication before the snapshot, worker and descriptor service, barriers, coherence, DMA occupancy, IRQ and deferred retirement at their owners. Include contention once.

Two catalog tickets occupy 16 bytes before rounding. Budget descriptor and completion storage separately, up to two checks per observation turn including obsolete requests and up to 24 bytes of successful Asset copies. A fixed resident binding can avoid queue traffic. No PB polling is required.

Independent enumeration of 144 integer delay combinations per model confirmed the latest observation at seven blocks for independent cells and ten when first collection gates second service. Each publication takes 0–2 blocks from eligibility and each ticket takes 0–3 more to observe. Checking only one ticket per turn can violate that premise. Admission, media readiness and final drain need separate bounds.

## Circuit and verification

For Tracks and Rhythm the validated map establishes deliberate absence. Busy or required lookup failure preserves selection. Late delivery triggers miss recovery. At frame 7000 the prepared hit splits block 218 into 24 old frames and eight replacement frames or silence. Pin ranges through last use. V08 should compare PC/WASM cuts and PCM, held B, stale releases, polyphonic chords, seeded transitions across 31/32, automation and choke with lead-compensated remote replay. Preserve unknown bytes and originals on cancelled export.

Unmodified pinned examples passed C++17 syntax and assertions with GCC 12.2, Clang 14 and Arm GNU 12.2.1 for Cortex-M0+ and M33 Thumb using -Wall -Wextra -Werror -fsyntax-only. Carry saturation, blocked heads, stale revisions, partial writes, precommit fault, cancellation and removal through Linux/Pi, browser, RP2040 and RP2350 Arm/Hazard3 replay. No provider execution, linked cost or physical latency qualification.
