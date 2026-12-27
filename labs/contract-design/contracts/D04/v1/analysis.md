# D04 · Who pays for a call and who owns its result?

## Agreed baseline and method

Read the primary tree at 25fb2407bd4de6cb048dd5e2ffde19a73145446f. History 92437f71 → c2d6f01b → e67adad3 → 3a51b7210ce367162545fa09c0f0e715133535c8 establishes the native design, inventory, HAL grouping and timing rules. References below are repository paths at that tree or numbered experiment packages, using their REVISION files. Followed all 22 predecessor commits via git show, checking final headers, clients and notes. Carry forward D01 lifetime, D02 ordered windows and D03 instance research from the pinned final chains in README.md. No dependency on retired designs.

[Native linking](../../../../../firmware/architecture/03-native-modules-and-linking.md) permits a stable function table and direct branches. [Execution](../../../../../firmware/architecture/08-module-execution-and-timing.md) charges all synchronous work to the caller. [Streaming](../../../../../firmware/architecture/04-storage-and-streaming.md) separates acceptance, data readiness and usable range. The five HAL families own devices. Processing owns ongoing prefetch. Libraries have no automatic scheduler allocation. Core 1 PB and Core 0 services are the baseline mapping, subject to the selected plan. Keep the PB closure in qualified internal SRAM including code, constants, tables, stack, helpers, descriptors and samples.

## Coverage matrix

[Inventory 07](../../../../../firmware/inventory/07-binary-module-plan.md) plus inventory 01–06 define the ownership and optional dependencies. All 57 units and 90 primary capabilities appear once below. The third column is observed evidence or the closest fixture. The last column is proposed use, including deliberate exclusions. A row is not a mandatory import. Reviewed the R204–284 package series by workload and followed the call, timing and lifetime cases below into code and traces. Peripheral results constrain admission only.

| Units | Capabilities | Evidence and limit | Smallest useful operation |
|---|---|---|---|
| P01–02 | M14–18,35,36,19 | R225/242 relay and timed generation | Snapshot routes and values once. Keep pending releases in processor. |
| P03–04 | M20,22–26 | R226/227 mixer and modulation | Read gains or modulation targets. Compute ramps locally. |
| P05–07 | M28–30,34,37,33 | R228/243/244 transport, playback, Keep 8 | Bounded seek/control and ready score view. Defer extraction and refill. |
| P08–10 | M50,53–55,51,52 | R229/245/246 voices, operators and partials | Inline oscillator helpers. Multiply cost by actual graph and voices. |
| P11–13 | M56,58,57,49,59 | R247–249 zones, choke and layers | Resolve bank once and pin clips. Charge layer expansion. No file service for resident kits. |
| P14–16 | M60,62,61,63,64 | R250/251/265 feedback, gain and spatial tails | Local coefficients and scales. Prepare history outside PB. |
| P17–18 | M65,66 | R230/231 conversion and analysis | Fixed pack or admitted rate work. Split longer analysis across turns. |
| P19–20 | M68–70 | R252/267 instruction paths and mixed ports | Bound imported functions inside each admitted call path. Reject arbitrary recursion. |
| P21–22 | M78,79,84 | R232/233 tape and CV | Reserve staged writes, read scale values. Never await storage or gate device. |
| P23–24 | M90,77 | R268/269 peer loss and stream gaps | RR owns network and refill. Submit once, consume valid completion later. |
| I01–03 | M39–41 | R256/257/220 pad, pedal, encoder | Direct intent or routed MIDI by choice. Preserve source ownership. |
| I04–05 | M42,47,43 | R221/239 lights and HID | Read applied feedback and normalize controls. No display dependency. |
| I06–08 | M44–46 | R258/259/222 browser, LCD, OLED and R235 input held | Observe revisions and request edits. Defer pixel traffic. No inferred physical input pass. |
| I09–11 | M48,83,72 | R260/272/261 macros, browser audition, Lua | Bound fanout, request selection, yield at capacity. Interpreter outside strict path until qualified. |
| L01 | M13,21 | R223 valid alternatives | One pending plan index, atomic musical change at next tick. |
| L02 | M27 | R224 owner ordering | Typed get/set for one value. Explicit batch for coherent multiwrite elsewhere. |
| L03 | M38 | R240 competing peers | Separate accepted from applied. Session layers own revision and deduplication. |
| L04 | M31,32 | R262 score edits | Edit a future revision, publish at cutoff. No undo computation inside PB. |
| L05 | M71,74 | R263 catalog and binding | Resolve stable identity before indexed lookup. Preserve active generation. |
| L06 | M73 | R264 pinned revisions | Typed handle and range descriptor. Hold buffers through cancellation and physical retirement. |
| L07 | M75,76 | R241 import and R230 samples | Only bounded conversion live. Parse containers and resolve assets offline. |
| L08 | M80,82 | R273 interrupted take | Stage save and flush separately. Preserve prior commit through failure. |
| E01–03 | M01–07 | R205/206/207/214/215/216/236 bootstrap, clock, memory, jobs, async, UI, load | Owner clock, ticket retirement, handoff and stopped loading. No boot slot during play. |
| E04–06 | M09–11 | R217/254/237 discovery, deployment and TDM | Match generations, isolate maintenance, allow remote lead. Never pass local pointers over wire. |
| E07–09 | M12,67,08,81 | R218/208/255 diagnostics, math and prepared image | Drop or count telemetry on full, inline arithmetic, activate separately after stop. |
| T01–03 | M85–87 | R212/213/234/253/270 schema, binding and resource checks | Resolve ABI, direct branches, memory and inclusive timing offline. |
| T04–05 | M88,89 | R274/204/271 workbench and test profiles | Replay native/WASM and inspect linked helpers. Host timing cannot qualify MCU. |

## Internal evidence, conflicts and choices

* **Original code.** At miniMIDI v1 0554c951f9e52ea1ed30e5dffdb40c7ba37192d5, [mod_DSP.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_DSP.h) gets buffers by reference time and masked slot. [exec_asm.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/exec_asm.cpp#L103-L177) selects wave parameters and indexed global buffers. Preserve direct headless access per labs/dsp-vm/docs/adr/0004. Use resolved D01 views and D03 ownership instead of consulting hardware time in helpers. Read as evidence only, root LICENSE unavailable at that revision.
* **Routing.** labs/orchestration/docs/adr 0002–0005 and 0009, labs/patchbay/docs/adr/0002 and src/engine.cpp at 76d3d1df distinguish requested and current wiring, Panic, ordinary Stop and activation. Direct calls bypass filters and recording. A MIDI release follows current wiring and may leave an older instrument sounding. R223 57e0a81d binding.c and golden.csv move from choice 0 to 1 at frame 288000. The richer editor can combine changes. This selector accepts one complete prevalidated alternative and reports busy on overlap. Plan compound swaps together. Drop prototype graph dimensions and per-read leases.
* **Values and actions.** R224 bc47de2f values.c validates every write before applying any. golden.txt retains revision 4 and its three values on error 5. R240 f6f72303 action.c and golden.csv clamp 127 to 100, expose revision 1, reject competing stale state and handle retry and reconnect. Keep explicit local range rejection in Trim. A UI wanting clamping or multiple writers supplies that policy and publishes the actual result. A ticket identifies work within one queue lifetime, never a remote client or durable edit.
* **Arithmetic.** R208 e559e604 numeric208.h and golden.txt distinguish fixed ties toward positive infinity from floating conversion. R230 6cad0aa5 pcm.c packs signed 16-bit samples into the upper two bytes of a 24-bit word. Verified its reference.pcm digest against golden.sha256. Keep a single fixed-size writer and D03 Gain. Full interpolation, ratios, clipping on decode and alternate widths belong to P17. The packer itself needs no wide multiplication, floating point or division.
* **Delayed data.** R215 c8a64a4b async215.c, golden.csv and evidence.txt separate staging, publication and later consumption. The 75-scenario replay and two-owner cancellation stress were for that implementation. R238 e39d6110 withheld the worker through 400 PB windows and quarantined late acknowledgements. R264 22bc5116 vfs264.c, golden.csv and evidence.txt cover 124 cases including failed flush and reverse completion. Keep opaque tickets, distinct active and published states, and stale rejection. Copy tiny descriptors only. D04 serializes queue mutation. It makes no two-core queue guarantee.
* **Library and storage.** R138 results/summary.csv shows a baseline mount maximum of 7630 microseconds. R161 PLAYER.md pins the first page and two rolling pages. R263 d93f4071 catalog.c, trace.csv and manifest.json separate program identity, candidate parts and activation. Rechecked both golden digests. Missing members must not swap a whole active program. A deliberate empty hit within a prepared program has different musical meaning. R269 9f814435 golden.csv records one miss even with zero injected stall for eight deferrals and 32 blocks in playback mode 0. Its 19-turn model includes 16 CPU copies. R279 evidence records storage stalls over 39 ms. Do not prescribe turns per cell, assume spare RR, or infer finite completion.
* **Device and timing limits.** R209–211/219 supply the communication, normalized control, pixel and audio contrasts to R238 storage. Direct windows suffice where already available. R214 returning overrun can defer RR. R261 full queue closes the command for explicit retry. Lua instruction count cannot bound its native call. R270 uses synthetic admission. R271/275 show helper and interference dependence. R276–278 finite USB and audio runs, R280–281 loading, R282–283 virtual recovery and R284 mixed interference do not qualify a new linked image. R284 reports normal mixed span maximum 10250 versus idle 2721 in its counters. Include synchronization, bus, interrupts and helper placement independently of measured object size.

The key numbered Firmware providers above carry MIT licenses. Refer to each package REVISION, LICENSE and asset notices for exact provenance. No code, media or golden fixtures imported. Synthetic PCM is original.

## Circuit and replay

R187–203 are format and behavior evidence. Retain the source archive, unknown bytes and assets across edit and export. Parse patches, scene chains, slices and control mappings during preparation. R198 history 200f9586 and R200 548fea90 labs/usb-descriptors/r198/render.js limit sample duration by the next lane trigger. Circuit/R200/retrigger.log records 24000 exact frames per profile, five cuts or four with the flip missing, and a preserved Tracks chord. R203 adds original ZIP opening. These do not prove physical device equivalence.

The executable tests both profiles as distinct ports, with the same four-way decision. A prepared hit plays, declared absence cuts the lane, pending at cutoff yields late and silence with separate drain, and saturation rejects admission without overwriting a request. Preserving an absent event matters because dropping it lets the previous hit continue. A busy load does not authorize an attack. Reject or reschedule the proposed plan before its deadline. Neither profile constrains unrestricted playback. Report approximations, discarded and unsupported features before writing a separate restricted copy with explicit approval.

V08 must replay R200 frames 0, 3000, 7000 and +12000 with another lane through 24000, missing flip, stale releases, independent synth, choke, automation, seeded decisions, scene boundary 31/32 and compensated remote lead. Also test byte-preserving round trip and cancelled export. This short synthetic fixture tests readiness and cuts only.

## Primary comparisons · accessed 2026-12-27

* [LV2 Worker 1.2](https://lv2plug.in/ns/ext/worker) separates sample loading and run-context response. It allows immediate offline execution. Adopt the separation. Keep scripted delayed completion in offline parity tests so a fast host cannot hide starvation. No host callbacks required. Specification marked CC BY-SA.
* [Zephyr message queues](https://docs.zephyrproject.org/latest/kernel/services/data_passing/message_queues.html) offer fixed item copies and nonwaiting puts. Their copying cost grows with item size. Retain small records and references. Do not purge outstanding musical work to make room. No RTOS dependency.
* [Pico SDK 2.1.1 queue.c](https://github.com/raspberrypi/pico-sdk/blob/2.1.1/src/common/pico_util/queue.c) and [SDK queue API](https://www.raspberrypi.com/documentation/pico-sdk/high_level.html) distinguish refusing a full queue from contending for its internal spinlock. The BSD-3-Clause implementation uses a blocking acquisition even on a try path. Keep Queue serialized by scheduling. A platform channel requires a separate latency audit.
* [PortAudio v19 callback guidance](https://portaudio.com/docs/v19-doxydocs/writing_a_callback.html) cautions against allocation, I/O and unpredictable synchronization. Apply that discipline transitively even to a short wrapper. Console output here runs outside PB. Desktop callback practice alone supplies no MCU bound.

Comparison only. No external source, document text or binaries redistributed. Unversioned pages use the access date. miniMIDI requirements govern.

## Proposed trade-offs and limits

Prefer a direct typed function with a plain value or void when it cannot fail. Status carries control outcomes where needed. A versioned C export supports optional native sharing. Each selected call site pays for its own imports. An always-indirect table or job allocated for each helper would add indirection and change scheduler admission. Hot direct bindings require relinking when providers move.

For one local route choice a pending byte and a flag suffice. For several in-flight operations keep a small fixed pool, scan for free space and the oldest waiting serial, then complete by index in either order. This avoids separate FIFO and free lists. A ring with a single reclaim cursor can strand free capacity behind a delayed head. At high N a separate index queue may justify its storage. A time-critical caller must admit the actual N and copies or move submission out of PB. At one submission per 48 kHz block the 32-bit serial lasts about 33 days. Budget session lifetime offline or use another qualified provider for longer streams. No rollover within a session.

D05 can instantiate the same Queue with a prepared range descriptor and a reply containing the valid extent. A 2 KiB operation costs one submission and one completion plus actual service work. The queue holds no payload bytes or DMA ownership primitives. Request and reply objects must be value-initializable, trivial and copy assignable. Use separate storage for all live inputs, outputs and ticket copies. Synchronize outside the pool. Foreign tickets are checked by address while both queues live. Never recycle queue identity with surviving references. For cancellation, dispatch and fail queued items without launching, or await confirmed quiescence of active work before fail. Drain every terminal result. Deliberately no forced reuse, automatic retry or independent cancel scheduler. Polling consumes metadata, so keep payload lifetime separate, especially when using D01 transfer tickets.

## Reproduction and qualification

Host command and actual trace in README.md. Rebuilt with GCC 12.2.0 adding -O2 -fsanitize=undefined -fno-sanitize-recover=all. Same output. Additional local checks linked a C11 caller of the trim export to a C++17 owner and read back 8192. Exercised FIFO after reusing slot zero ahead of an older queued slot, reverse completion and failure. Packed every signed 16-bit value in successive 32-sample groups and compared against zero low byte plus the original unsigned bit pattern. Queue<int,int,0> failed its static assertion. No serial exhaustion stress run.

```sh
em++ -std=c++17 -Wall -Wextra -Werror -O2 examples.cpp -sENVIRONMENT=node -o demo.js
node demo.js
for cpu in cortex-m0plus cortex-m33
do
  arm-none-eabi-g++ -std=c++17 -mcpu=$cpu -mthumb -Os -fno-exceptions -fno-rtti -Wall -Wextra -Werror -c examples.cpp -o "$cpu.o"
  arm-none-eabi-nm -u "$cpu.o"
  arm-none-eabi-nm -SC "$cpu.o"
done
```

Emscripten 3.1.64 and Node 22.24.0 returned identical musical lines and queue 44 ticket 12 clip 8 packed 96. Arm GCC 12.2.1 compile-time checks gave 44 bytes for Loads<2>, 12 per ticket, 3 for Routes<2>, 2 for Trim and 96 for Packed24 on both targets. M0+ and M33 object bodies respectively in bytes were trim setter 22/18, submit 60/58, start 64/66 and poll 62/64. Unresolved memset and printf on both, plus memcpy on M0+. Audit linked helpers separately. These sizes exclude callees and cannot predict cycles.

W and W+ need browser adapters. P and L cover desktop x86 and Linux Pi Zero. A uses Android native. M0 and M33 use separate profiles in standalone and stack S builds. RV and ESP32-S3 E require their own ABI and placement qualification. Prefer fixed PCM and 16-bit operands on M0+. D03 Fixed16 widens products for correct saturation. Evaluate D03 Floating<float> for M33 or Pi and float/double for desktop only under separately admitted build identities. No D04 arithmetic or queue policy depends on a runtime target tag. The similarly named RP2040-PiZero is an MCU.

V04 must test actual service cadence, occupancy, stalls and completion handoff. V06 must bound native imports and interpreter suspension. V07 owns physical interference and DMA. V08 owns integrated temporal parity. This draft proves serialized behavior only, with no autonomous worker, physical timing, OS scheduling, full storage service, production image or concurrent publication claim.
