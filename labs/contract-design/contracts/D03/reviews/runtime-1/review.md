# D03 runtime review 1 — approve

No material API gap found. One typed job per owner and one native entry per batch cover the demonstrated uses. Keep voice policy out of the ABI. The following refinements are optional.

## Work that admission must count

* **Minor, tighten the Manager bound.** The draft ceiling is safe but charges a full pedal release and tail cleanup repeatedly. Let A and O count attacks and note releases in E events. At most N+A occupied slots can exit by theft or tail completion (initial occupants plus arrivals). At most N+O transitions into tail can occur (initial pedal holds plus new note releases). Each such exit or transition calls remove with at most N rank visits. A free-slot remove returns immediately. The outer event and render scans use at most (E+32)N visits. Thus (2E+32+2N)N suffices since A+O ≤ E. For three voices and 51 events this gives 420 versus 996 slot visits. Include constant work and call overhead separately. This analytical bound needs no new planner field or runtime state. One simultaneous pedal lift can still be quadratic.
* **Minor, reduce rank maintenance if measured hot.** In Manager::remove skip the scan when removing the newest occupied rank (rank+1 equals ledger.used). No higher rank can change. Saves one N-slot scan on such exits, especially solo steals and releases, at the cost of a compare on other removals. Keep the same bound, FIFO ledger and planner. Test simultaneous pedal release and tail theft before adopting. R229 and R249 justify preserving stolen-key obligations. A per-key counter reset on theft would break my client.
* **Minor, setup math.** My ordinary const table construction brought double multiply, divide, add and conversion helpers into the M0+ object. Prefer the draft example's constexpr preparation for static waves. Keep runtime tuning in stopped setup and inspect the linked closure. This saves setup work without changing the table or planner. The phase kernel needs no per-frame frequency conversion.

Arm GCC 12.2.1 M0+ -Os emitted 26 bytes for duo_pb, 144 for Manager::run, 368 for event and 60 for remove. These are object bodies, excluding callees. The wrapper calls typed pb. The event and render paths contain direct calls to remove. A function pointer at a dynamically bound entry can add one indirect call per job. No virtual voice dispatch. The two-slot probe visits 64 render slots per block plus event and rank work. Scaling by voice count alone misses R245 operator graphs and R246 partials. Bind Work to the audited processor, arithmetic profile and image. Never infer cycles from these sizes.

The pinned Arm layouts give 300 bytes for one trio versus 840 for three solos before mixers, routing and intermediate storage. Share the 320-byte table. Batch rendering writes 64 PCM bytes directly. Three stems and two mixer outputs write 320 bytes and add two calls with possible earlier clipping. The example's 32-frame comparison is valid for its nonsaturating inputs. Resolve D01 pointers once per port. Include rotation clears, the limiter's up to 51 checked appends (255 logical event bytes), downstream consumers and up to 32L sample reads plus 51L choke checks for L sampler lanes.

Use internal SRAM for playback code, linked helpers, tables, active clips, private state and stack. Pin assets until quiescent stop. Keep PB and RR serialized. One lamp retry writes at most one byte and never waits. Idle under pressure guarantees no delivery deadline. Budget external staging, synchronized publication and retirement, FIFO, DMA contention, IRQ service and cancellation separately. A returning overrun still needs scheduler handling (R214). Discard partial fault output and retire dependent work before restarting.

## Independent executable evidence

I ran the client before reading the draft example and analysis. Two owners share one table. At frame 8 a softer repeated C steals the first C. Its stale release leaves the replacement and E audible through frame 30. The real release at 31 leaves E alone at 512 next block. Stop and prepare reset the lead. The other owner stayed silent. Full TX deferred the indicator until drain, then exactly one byte appeared.

From repository root, GCC 12.2.0 host with standard headers. The root D03 draft pins both approved dependencies below.

```sh
t=$(mktemp -d)
c=labs/contract-design/contracts
h=0b3c2bcbce21f22eaf976d13cffb15686d3ae8d3
src=$c/D03/reviews/runtime-1/client.cpp
mkdir -p "$t/D01/final" "$t/D02/final" "$t/D03/v1"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$c/D01/final/contract.hpp > "$t/D01/final/contract.hpp"
git show 29dfd601b3bfb0fe36403539b1da50f6165921b1:$c/D02/final/contract.hpp > "$t/D02/final/contract.hpp"
git show "$h:$c/D03/v1/contract.hpp" > "$t/D03/v1/contract.hpp"
c++ -std=c++17 -Wall -Wextra -Werror -I"$t/D03/v1" "$src" -o "$t/client" && "$t/client"
arm-none-eabi-g++ -mcpu=cortex-m0plus -mthumb -Os -std=c++17 -I"$t/D03/v1" -c "$src" -o "$t/p.o"
arm-none-eabi-nm -SC "$t/p.o"
arm-none-eabi-objdump -drC "$t/p.o"
git show "$h:$c/D03/v1/examples.cpp" > "$t/D03/v1/examples.cpp"
(cd "$t/D03/v1" && c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo && ./demo)
```

Both host exits were zero. Client then demo printed

```text
chord=1536 steal=768 held=768 other=0 bytes=304
retry=1 reset=0
solo 4096 stolen 2048 pedal 2048 tail 1024 end 0
trio 6144 velocity 63
matched 32 frames; mono 288 trio 312 table 320 bytes
Tracks retrigger 1100 flip 2100 CC 1100 missing 100 choke 2100 bus 3622
Rhythm retrigger 1100 flip 2100 CC 1100 missing 100 choke 2100 bus 3622
lamp 1 fixed half 0 float half -1
```

The example exercises real header operations including ledger exhaustion and stopped recovery. The negative half-step differs by declared arithmetic profile. Replay steals, tied releases and profile rounding on RP2040/RP2350, Pi, desktop, mobile and WASM. Tracks and Rhythm cover synthetic flips, stale offs, CC7, missing hits and choke. Preserve V08's actual repeated hit positions, sustained B and independent Tracks chords. Host execution and object inspection only. No timing, concurrency or audio hardware qualification.
