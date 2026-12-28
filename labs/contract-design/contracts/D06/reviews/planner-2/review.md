# D06 planner pass 2 — approve

The material binding issue is resolved. All three first-pass handoffs trace to b574371077555f1b0df48c25df9560177d002b39. The refined header checks exact declared signatures before erasing types. Both v1 failures now fail compilation. No new runtime mode or provider-specific planner path is needed.

## 1. Independent extension

I bound two const lvalue-qualified block observers and two lvalue-qualified service counters to separate logical cores. The first core retained its valid bindings after a replacement plan illegally shared a service owner. Starting above 2³³, both observers received the full block. A simulated 201-cycle return against 200 still ran the second observer and deferred the local service without a deadline miss. The peer received its own turn. At 200 the next block granted the deferred turn. Idle counted as an invocation only.

The old COPY_OWNER and SHORT_CLOCK probes now fail with the required free-function signature diagnostic. My SHORT_MEMBER build independently rejects a 32-bit member argument. The valid free function still recorded 4294967303. This closes the accidental owner copy and truncation paths. Internal narrowing and aliases behind base references remain provider and linker responsibilities.

## 2. Remove the examples

An isolated include and both probes compiled with the pinned D03R, D02 and D01 headers and standard headers alone. D04R-final 921ae0ce9ee519f2e130042d43241aa90c8d2fc8 and D05-final 1bc8258189cd4e65068630f8813f5276ddeab685 remain integration references for inclusive costs and service retirement. No application, driver or replacement scheduler was needed.

## 3. Coverage

The following combines my executed checks above with inspection of the pinned draft analysis and v2 responses.

* E01–03 and T01–03 own epoch, activation and closure. Wide clock delivery and the distinction between returning overrun and lateness address R206/R214. A nonreturning job still needs an independent supervisor.
* P01–07 and P21–22 compose ordered D02 windows and D01 views. Reserve expansion and releases. Discard failed destinations before later readers. P08–18 require actual layer, kernel and history costs. P19–20 and L01–08 require verified transitive bounds. D09 owns Lua slicing.
* P23–24 and I01–11 need progress and publication deadlines. The prior probe reproduced the 100/101-frame rejection boundary and missed cadence. A grant alone cannot guarantee a refill. R275/R284 interference results are profile-specific. Verify banks, priorities, mandatory HAL and IRQ work separately.
* Tracks and Rhythm require scene burst capacity, generation lifetime, ordered 31/32 transitions and safe cutoff handling. Keep independent Tracks chords, missing-flip cuts, choke and stale releases in providers. V08 still needs repeated R200 flips, sustained B through 24000 frames and compensated remote timing. No musical parity claim from these probes.

## 4. Planner uniformity

One group preparation handled a mixed 120 MHz core and a service-only 96 MHz core at 48 kHz. Their periods are 80000 and 64000 cycles. The shared-owner rejection preserved the complete previous group. The prior probe also rejected a 499-cycle reserve for a 500-cycle entry. Keep sum of inclusive PB bounds, maximum single RR step, mandatory service and margin separate. Require actual rates, placement, SRAM closure, alias checks and bus interference evidence. Check completion again after external work. Spare time authorizes no extra turn.

## 5. Unused cost

The header diff confines the fix to type traits and compile-time checks. On x86-64 Entry stayed 24 bytes, Core 32, Plan 56 and optional Cadence 16. Two PB entries required six clock reads when deferred and seven when granted. The service-only peer used three. One PB with no turns used three versus five with service. The empty list retains a cursor and list check. There is no per-sample dispatch or runtime signature test. Synthetic elapsed values establish behavior only. Requalify linked helpers, publication, timing and concurrent access on desktop, WASM, Pi, mobile and both Pico families.

## Local verification

From this review directory with Debian GCC 12.2.0. This stage contains no publication page. The local check covers the committed review bundle and builds.

~~~sh
root=labs/contract-design/contracts
tmp=$(mktemp -d)
mkdir -p "$tmp/D01/final" "$tmp/D02/final" "$tmp/D03R/final" "$tmp/D06/v2"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$root/D01/final/contract.hpp > "$tmp/D01/final/contract.hpp"
git show 29dfd601b3bfb0fe36403539b1da50f6165921b1:$root/D02/final/contract.hpp > "$tmp/D02/final/contract.hpp"
git show cdcf44caa919773c02e4480f445d1b9b5e8014ed:$root/D03R/final/contract.hpp > "$tmp/D03R/final/contract.hpp"
git show 9d1424a4071ea240fcac1e7ade44c87169586e81:$root/D06/v2/contract.hpp > "$tmp/D06/v2/contract.hpp"
git show 287e5fe21bef5bd20ee3fa09d18b363d4ff66cb2:$root/D06/reviews/planner-1/client.cpp | sed 's@D06/v1@D06/v2@' > "$tmp/prior.cpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$tmp"
echo '#include "D06/v2/contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
for src in client.cpp "$tmp/prior.cpp"; do
  c++ $flags "$src" -o "$tmp/client" && "$tmp/client"
done
! c++ $flags -DCOPY_OWNER -fsyntax-only "$tmp/prior.cpp"
! c++ $flags -DSHORT_CLOCK -fsyntax-only "$tmp/prior.cpp"
! c++ $flags -DSHORT_MEMBER -fsyntax-only client.cpp
~~~

Expected and observed silent include success, two zero exits and three intentional static assertion failures. The last two lines below are the distinct diagnostics.

~~~text
block=8589934612 grants=1/1 reads=6/7/3 entry=24
expected=4294967303 seen=4294967303
reads=3/5 calls=1 core=32 plan=56 entry=24 cadence=16
bind a Result function taking (T&, Block) noexcept
bind a Result member taking () or (Block) noexcept on T
~~~
