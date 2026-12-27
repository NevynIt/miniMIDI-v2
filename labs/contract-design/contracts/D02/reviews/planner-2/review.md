# D02 planner review 2 — approve

Both material issues and the route narrowing concern are resolved. I traced both first-pass handoffs to draft 6ed657eae10ef4eda6f2d2c0b00bffba95d2bb24. Its D01-listen prerequisite adds no code dependency beyond D01-final.

## Admission and use

* **One ordered sink.** MidiWindow::fits rejected 50 + 2 at compile time in my probe. Forcing that merge returned full with both inputs intact and no published prefix. A distinct 49 + 2 fixture delivered a ten-note chord, 39 controls and a velocity-zero release before its velocity-97 retrigger. These are separate workloads. Never remove a required pedal change to make a plan fit.
* **Release protection.** The refined example rejects 48 + 4, discards the stale trial and routes an independent display CC separately. The ordered instrument receives release 44, retrigger 44 and release 48 exactly once each at the end. This resolves the prior fallback without a second traversal API. Count pending releases, sustain and repeats at each intermediate and sink. Unexpected live overload still requires bounded retention or a reported fault and owner cleanup.
* **Lifetime.** Pair, access and detach now distinguish non-consuming access, last-reader clearing, persistent byte queues and outstanding D01 work. My next MIDI block was empty at the endpoint while the scheduled release landed at offset zero. Reattachment rejected the old session and the independent serial command and reply survived. Retire copied future events and release old ownership before rebinding. A generation check cannot revoke a copied port.
* **Binding.** preparePort accepted 255 and rejected 256 without mutation. Check its result before use and enforce uniqueness offline. Passing an unchecked integer directly to a Byte parameter still permits narrowing. The header now states the precondition. No per-event validation of the registry is needed.

## Uniformity and cost

No new provider variant, configuration field or dependency. Pitch and note are compile-time conveniences. All MIDI producers retain the same five-byte event, optional offset argument and 256-byte window. Group adjacent inputs without changing tie order. The response's 48,1,1,1 example reduces writes from 150 to 56 with two scratch windows. My probe exercises individual schedule calls. Prefer the example's single checked edit for grouped production. ByteStream measured 66 bytes here. Narrow cursors save state, while the reported Arm object growth warrants linked checks before claiming speed.

Minor editorial suggestion only — remove the repeated preparePort boundary test inside the example's Circuit loop. The opening test already covers it.

## Reproduction

I ran the independent client before reading the example and responses. From the review directory with GCC 12.2.0 and standard headers, both exited zero.

~~~sh
pin=f58862f6e9dad19af039449a0dedff88dcfccb78
base=1849d20afadfa6b5a44754b4488567036c44d024
root=labs/contract-design/contracts
tmp=$(mktemp -d)
mkdir -p "$tmp/D01/final" "$tmp/D02/v2"
git show "$base:$root/D01/final/contract.hpp" > "$tmp/D01/final/contract.hpp"
git show "$pin:$root/D02/v2/contract.hpp" > "$tmp/D02/v2/contract.hpp"
c++ -std=c++17 -Wall -Wextra -Werror -I"$tmp" client.cpp -o "$tmp/client" && "$tmp/client"
git show "$pin:$root/D02/v2/examples.cpp" > "$tmp/D02/v2/examples.cpp"
(cd "$tmp/D02/v2" && c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo && ./demo)
~~~

~~~text
badAccepted=0 port=255 accepted=51 tie=0/97
nextOffset=0 staleRejected=1 command=7,0 reply=42
chord 10 merged 16 velocities 0/91 routed 12
burst 48 ordered 51 separate CC 1 final release count 1
Tracks chain 31/0 seed first 1 seed first 0 flip offset 24
Rhythm chain 31/0 seed first 1 seed first 0 flip offset 24
reply OK session 1 -> 2 pending 0 other port 1
~~~

Host functional approval only. Repeat V03 pressure, fanout, tie order and detach on PC/WASM, Pi, mobile and RP2040/RP2350. Tracks and Rhythm share prepared decisions and 31/0 timing. V08 still needs missing flips, sustained lanes, stale releases, independent Tracks chords and compensated remote replay. Audible publication, concurrent transport and physical timing remain unverified here.
