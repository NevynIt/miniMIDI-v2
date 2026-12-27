# D05 planner pass 1 — approve

One range rule handled two independently active bindings. The five families retain their natural representations. No material gap found for serialized owners. Two minor documentation edits would help with integration and startup accounting.

## 1. Independent extension

I overlapped an immutable display transfer with a writable native PCM16 page. The first run used mono. After seeing similar geometry in the draft diagnostic I changed the retained probe to padded RGB565. The final pixel at (2,1) wrote 1F F8 and preserved padding. Column 3 failed. A display ticket could not finish the PCM operation even though both use the same D04R ticket type.

The PCM lane rejected odd offset 1 and a 2048-byte range crossing extent 8192. At offset 6144 it dispatched the entire range once. Posting 2046 bytes succeeded as a notification but blocked resubmission until failed collection. Poll exposed no prefix. A new request rejected the previous ticket. Display collection succeeded while PCM remained pending. The simulated device filled the retry and collection returned 2048 bytes with last sample 72. This tests interleaving under one owner. It does not measure asynchronous hardware progress.

## 2. Remove the examples

An isolated include and executable used only the D05 header and pinned D01 and D04R finals. Their revisions appear below. No consumer support, D03, D04 or SDK was required. D02 is an explicit additional include for communication and endpoint pairs as documented in the draft README.

Minor edit beside the opening comment — identify D02 as an optional explicit include and clarify that one duplex Endpoint owns both directions. The current “per direction” wording can suggest two Endpoint instances. R209 communication and paired control bindings benefit from keeping one detach generation. No new field or dependency needed.

## 3. Coverage

The pinned analysis matrix supplies the following mappings. I executed control, pixel and storage checks. Audio and communication here are inspection of the owner rules and draft acceptance evidence.

| Family and units | Evidence and limits |
|---|---|
| Communication, P01–02 M14–19/35–36 and I01–03 | R209 and D02 retain ordered MIDI and independent byte queues. Reserve release capacity and preserve endpoint identity. Framing and pacing belong to adapters. |
| Audio, P03–18 | R219 and R278 require channel readiness, epoch and lead beyond a readable pointer. Use D01 planar tracks and check one reservation per track. Effects and voices share prepared data without per-voice HAL jobs. |
| Controls, P22 M84 and I01–05 | My two-event window rejected a backward release, retained same-frame gate on/off order at frame 31 and refused a third event. R210 calibration and held-state reconciliation remain external. |
| Pixels, I04–08 | The 16-byte padded tile exercised output freezing and stride. R211 wire layout and refresh scheduling stay with the adapter. |
| Storage, P21/24 and L05–08 | The short-read test demonstrates exact publication. R215/R238 require confirmed retirement. Generation activation, durable flush and failed writes need higher-level handling. |

P19–20 and I09–11 need bounded imports. P23, L01–04, engine and tools retain progress, binding, scheduling and offline validation. No sixth family or application tag is warranted.

Tracks and Rhythm require enough lead for simultaneous scene bursts while old generations remain pinned. A 2048-byte mono PCM16 page covers 21.33 ms at 48 kHz. R279's cited 39.112 ms SD interval already exceeds that. Reject unsupported refill assumptions or pre-stage and define fallback. Missing flips cut the lane, pending at cutoff requires silence and later drain without replay, and busy admits nothing. V08 still needs repeated R200 flips, sustained B, independent Tracks polyphony, choke, stale releases, automation and compensated remote timing.

## 4. Planner uniformity

The same constexpr D04R predicate admitted both submit members at a synthetic 27-cycle allowance and rejected 26 for output. These numbers test arithmetic only. Array capacity, element alignment and object length are independent checks. Keep one pinned buffer and object generation per lane. Resolve resource conflicts, DMA visibility, accessible SRAM, hardware count units, pins, IRQ, bus, PIO and core assignment offline. Budget separate active buffers for overlap. Render into disjoint storage while refreshing.

Each lane uses one D04R slot. Submit and start inspect at most one slot each. Completion and collection are indexed. Charge descriptor copies, handoff synchronization and any physical segmentation separately. A short completion invalidates the logical range. Timeout cannot release storage. Stop admission, quiesce devices, drain terminal tickets and stale callbacks before address reuse. Include mandatory service and interference in the 666.67 microsecond block budget. V04/V07 must establish throughput and physical retirement on actual profiles.

## 5. Unused cost

Debian GCC 12.2.0 x86-64 at -Os, excluding main and diagnostics from both objects:

| Bytes | Mark only | Add global Output and submit |
|---|---:|---:|
| mark symbol | 31 | 31 |
| .text | 31 | 154 |
| .bss | 16 | 80 |
| .text.startup | 0 | 64 |
| .init_array | 0 | 8 |

The minimal object contains just mark and tile. The enabled object adds a 123-byte offer body, 56-byte lane and eight bytes of BSS alignment gap. Live tickets cost 16 each separately. Controls<2> measured 28 bytes. No control array, queue or timing metadata is mandatory for marking pixels.

Minor edit to cost guidance — account for construction when placing a lane at static scope. The enabled host object has a startup function and initializer entry. The draft's size markers measure storage without constructing a lane. Verify startup support or construct during stopped setup for both display and storage. This cost occurs outside transfers. Recheck linked placement, stack and timing on RP2040, RP2350, Pi, desktop, browser and mobile. No cycle or hardware qualification follows.

## Local reproduction

From the review directory. Local publication evidence is the committed review bundle. The draft has no final page.

~~~sh
root=labs/contract-design/contracts
tmp=$(mktemp -d)
mkdir -p "$tmp/D01/final" "$tmp/D04R/final" "$tmp/D05/v1"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$root/D01/final/contract.hpp > "$tmp/D01/final/contract.hpp"
git show 921ae0ce9ee519f2e130042d43241aa90c8d2fc8:$root/D04R/final/contract.hpp > "$tmp/D04R/final/contract.hpp"
git show cd6695bd5fdf3266b896024ea1c1b88b0fd01eab:$root/D05/v1/contract.hpp > "$tmp/D05/v1/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$tmp"
echo '#include "D05/v1/contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
c++ $flags client.cpp -o "$tmp/client" && "$tmp/client"
c++ $flags -O2 -fsanitize=undefined -fno-sanitize-recover=all client.cpp -o "$tmp/checked" && "$tmp/checked"
for option in -DDIRECT ''; do
  c++ $flags -Os -DOBJECT $option -c client.cpp -o "$tmp/test.o"
  size -A "$tmp/test.o"
  nm -SC "$tmp/test.o"
done
~~~

Expected and observed silent include success and exit zero with the following trace for each executable.

~~~text
tile=16 range=2048 last=72 edges=2 lane=56 ticket=16 controls=28
~~~
