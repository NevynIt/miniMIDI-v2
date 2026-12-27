# D03 planner review 2 — approve

The refined owner recovery rule closes the material first-pass issue. Both first reviews trace to draft 0b3c2bcbce21f22eaf976d13cffb15686d3ae8d3. I checked the responses and timing note after running my independent client.

## Recovery and composition

* My two-voice client filled the FIFO ledger with 1285 full windows. The native PB entry faulted at frame 19 on the next attack and typed RR returned stopped. The owner called discard on the exclusive +2 output before advancing three blocks. All 32 samples read from history were zero. Stop and fresh preparation restored silent operation. The example independently observed partial PCM at frame 30 and verified current and history after recovery.
* Null tables failed preparation. A zero ceiling failed before mutating a populated limiter destination. MIDI discard reset its count and preserved the 51-event source. One owner rule covers both entry paths. Charge a 64-byte PCM clear or MIDI count reset per failed destination, with no copy on success. Suppression must cover every delayed tap. Clearing cannot settle outstanding note ownership or authorize replay.
* Job now states reset, pinned asset, call order, view lifetime and result requirements. Use exact in-place Mixer or Gain only at last use. Keep limiter output separate. The planner can allocate accordingly without probing providers. Work::hasRR means one bounded step per grant. The static arities, voice capacity and rate remain common. No new provider variant, runtime mode field or dependency.
* Keep the tighter manager estimate. At most N initial occupants plus A attacks can be removed by theft or completion. Up to N initially sustained voices plus O releases can enter tails. Including event and frame scans gives at most (2E + 32 + 2N)N visits, 420 for E=51 and N=3. This excludes instruction, helper and dispatch costs. A pedal lift can still be quadratic. Budget linked arithmetic, layers, placement and RR separately. The example's 32-frame equivalence is limited to the pre-separated nonsaturating chord.

## Reproduction

From this review directory with Debian GCC 12.2.0 and standard headers. All three executables exited zero. The client uses a stationary test wave to isolate level and reset behavior.

~~~sh
root=labs/contract-design/contracts
tmp=$(mktemp -d)
mkdir -p "$tmp/D01/final" "$tmp/D02/final" "$tmp/D03/v2"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$root/D01/final/contract.hpp > "$tmp/D01/final/contract.hpp"
git show 29dfd601b3bfb0fe36403539b1da50f6165921b1:$root/D02/final/contract.hpp > "$tmp/D02/final/contract.hpp"
pin=920eb177d50a33d562777ef9ecd171c3bf7ea913
src=$root/D03/v2
git show "$pin:$src/contract.hpp" > "$tmp/D03/v2/contract.hpp"
c++ -std=c++17 -Wall -Wextra -Werror -I"$tmp" client.cpp -o "$tmp/client" && "$tmp/client"
git show "$pin:$src/examples.cpp" > "$tmp/D03/v2/examples.cpp"
(cd "$tmp/D03/v2" && c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo && ./demo)
git show "$pin:$src/TIMING.md" | sed -n '/^```cpp$/,/^```$/p' | sed '1d;$d' > "$tmp/D03/v2/timing.cpp"
(cd "$tmp/D03/v2" && c++ -std=c++17 -O2 -Wall -Wextra -Werror timing.cpp -o timing && ./timing)
~~~

Client and example output

~~~text
badSetup=1 retained=51 discarded=0 source=51 delayed=0 reset=0
solo 4096 stolen 2048 pedal 2048 tail 1024 end 0
trio 6144 velocity 63
matched 32 frames; mono 288 trio 312 table 320 bytes
Tracks retrigger 1100 flip 2100 CC 1100 missing 100 choke 2100 bus 3622
Rhythm retrigger 1100 flip 2100 CC 1100 missing 100 choke 2100 bus 3622
fault frame 30 3232 delayed 0 MIDI 0
lamp 1 fixed half 0 float half -1
~~~

The timing probe confirmed 241 versus 193 bytes for 48 events and 256 versus 205 for 51. All require four D01 cells. Flattening offsets reduced nonzero samples from 20 to 4, moved 3000/7000 to 2976/6976 and widened the 31/32 gap to 0/32. Retain one timed representation. Tracks and Rhythm cover flips, missing clips, stale releases, automation and choke alongside a previously rendered chord. V08 still needs live sustained polyphony and compensated R200 replay. Repeat V02/V03 fault isolation and steals on desktop/WASM, Pi, mobile and RP2040/RP2350 as applicable. Host checks do not qualify physical timing, concurrent service or audible publication.
