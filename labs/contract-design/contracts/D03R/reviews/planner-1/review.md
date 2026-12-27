# D03R planner pass 1 — approve

One entry declaration now distinguishes background work from a processor with zero block ports. This resolves the original audit's service export gap without requiring a fake block method. No material planner issue found. The five answers below concern the generic contract. Musical parity and platform admission remain separate.

## 1. Independent extension

I built the probe against the pinned header before reading the draft's diagnostic. Tap compares a selected frame in two PCM planes and writes one owner observation. Ack consumes a pending byte in a service turn. Both declare Work and typed Setup. Only Tap defines Ports. Both rejected bad setup (frame 32 and null binding), recovered by preparing valid bindings, ran through their C symbols and rejected calls after stop. The unequal samples at frame 31 produced zero. Ack cleared its flag then returned idle on the next grant.

I exercised Voices independently. Starting 2, 0, 1 filled the bank. Excluding 2 selected 0. Refreshing 0 made it newest without moving 2. Invalid retirement failed, then retiring 2 exposed vacancy 2 and left 1 oldest. Rank does not establish note identity. A consumer must resolve pending releases before replacing a slot.

## 2. Remove the examples

An include-only translation unit compiled silently. The executable also used only D03R, approved D02 and transitive D01 plus standard headers. No consumer support, previous processor, D04 or runtime registry was needed. Work, Job and the native macro expose the necessary wiring. Minor editorial suggestion: put the accepted lowercase macro tokens and the fact that RR alone needs neither Ports nor process beside the macro. The README already explains both.

Keep the original D03/D04 build isolated. The approved D04 dependency on the old sample types is a separate D04R migration. Matching C signatures alone cannot certify context compatibility. Bind the exact revision, schema, entry set, alignment and target ABI.

## 3. Coverage

I counted 24 processing units and 46 distinct capability IDs in the pinned audit CSV, 57 units and 90 IDs overall. The mapping below reads that CSV with the v1 analysis deltas. Only the probe results above are my executions. The audit verdicts describe the earlier header.

| Units and capabilities | Evidence and admission consequence |
|---|---|
| P01–02 M14–19,35–36 | Compose D02 source, transform or both. R225/R242 require expansion and pending releases to fit each output. |
| P03–04 M20,22–26 and P17–18 M65–66 | My two-plane sink ran. Compose mixer, conversion, modulation and analysis with declared views. Charge matrix dimensions and snapshot before RR. |
| P05–07 M28–30,33–34,37 | Compose ordered block identity with score and retained transport state. A seek needs the owner's prior-note policy. |
| P08–13 M49–59 | Slot operations executed. R229, R245–249 need private kernels, ownership and bounded operators, partials and layers. Directed lanes can omit ranks. |
| P14–16 M60–64 | Compose external exclusive history. R265's 15232 bytes still count outside sizeof(Job). Reset before prepare and retain through stop. |
| P19–20 M68–70 | Typed native ports compose. Reject the R266 limited backend for full D02 traffic. Interpreter bounds and Lua suspension need separate proof. |
| P21–22 M78–79,84 | Compose retained PCM and offset events. Storage retirement and physical CV deadlines belong to storage and HAL. |
| P23–24 M90,77 | RR-only native shape executed. R268/R269 progress requires a service budget and an independently proved cadence. |

I01–11 own surfaces and feedback. Bounded reports may use RR. L01–08 provide caller-paid services. E01–09 own loading, scheduling, exchange and interference accounting. T01–05 prepare, validate and replay. No mandatory PB instances for these groups. Tracks and Rhythm can compose D02 order, pinned generations and directed lanes. Keep missing-flip cuts, stale releases, choke and automation distinct from independent Tracks chord ownership. V08 must verify sustained B through 24000 frames, repeated R200 flips and compensated remote timing. No profile tag is needed.

## 4. Planner uniformity

The same compile-time fits check accepted both jobs at 48 kHz with two PCM inputs and service available. It rejected Tap with one input and Ack without service. BAD_RR separately proves the header rejects a background-only declaration with a block input. These are partial checks. Work cannot verify that provider code honors its declaration.

Use one admission rule across pb, rr and both. Bind the declared entries, typed views, ownership and transitive helpers. Count shared code and immutable tables once, each live context and exclusive arena separately. Check aliases, lifetime, rate, 51 records per MIDI input, output expansion and fault disposal before readers. Reject missing bounds. Include all PB calls, eligible service, required I/O, IRQ, bus and scheduler margins per core. At 48 kHz the shared block interval is 666.67 microseconds. Require the complete baseline MCU playback closure in SRAM. Never infer entry presence from arity. The repeated export token is statically checked and avoids runtime dispatch.

## 5. Unused cost

On x86-64 Tap occupied 3 bytes and Ack 16 including alignment. Work measured 16 bytes as a type and is static. Neither job embeds ranks. Adding Voices<3> costs 8 bytes of state independently of the kernels. The optimized object exported tap_pb (21 bytes) and ack_rr (16 bytes), plus prepare and stop for each. No tap_rr or ack_pb. Symbol sizes exclude callees and cannot price execution.

Vacancy, oldest and occupied replacement each cost at most N slot visits plus predicate work where applicable. Refreshing N slots can cost N². Fixed lanes avoid all scans. A three-voice batch can traverse one D02 input and render 96 voice frames. Three solo calls and two mixing calls add routing and 64 mix frames, with potentially different clipping. No universal voice budget follows. Repeat V02/V03 on desktop/WASM, Pi, mobile and RP2040/RP2350 as applicable. No hardware or timing qualification here.

## Reproduction

From this review directory with Debian GCC 12.2.0. The draft handoff also pins the original D03 final 0620a6f305562ab0af654d2689dea2aded1c5a2c and audit 358866cc21ad0c46d3907133539fc1e47bf44939 as evidence.

~~~sh
root=labs/contract-design/contracts
tmp=$(mktemp -d)
mkdir -p "$tmp/D01/final" "$tmp/D02/final" "$tmp/D03R/v1"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$root/D01/final/contract.hpp > "$tmp/D01/final/contract.hpp"
git show 29dfd601b3bfb0fe36403539b1da50f6165921b1:$root/D02/final/contract.hpp > "$tmp/D02/final/contract.hpp"
git show 6badfa06091eb0c5f6b173d34bfefb3ad7eed6c0:$root/D03R/v1/contract.hpp > "$tmp/D03R/v1/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$tmp"
echo '#include "D03R/v1/contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
c++ $flags client.cpp -o "$tmp/client" && "$tmp/client"
c++ $flags -Os -c client.cpp -o "$tmp/probe.o"
nm -S --defined-only "$tmp/probe.o" | grep -E 'tap_|ack_'
c++ $flags -DBAD_RR -fsyntax-only client.cpp
~~~

Expected and observed normal exit zero with the following trace. The final negative compile intentionally exits nonzero with “static assertion failed: invalid rate or entry dimensions”.

~~~text
same=0 flag=0 victim=0 vacant=2 PB=3 RR=16 ranks=8 work=16
~~~
