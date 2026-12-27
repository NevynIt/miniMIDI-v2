# D06 planner pass 1 — changes requested

Keep the cooperative plan and compact lists. One material issue remains in Entry::bind. Two signatures outside the documented contract pass the typed binding, preparation and tick checks while silently losing state or time.

## 1. Independent extension — binding failure

I used a block stamp and an unrelated no-argument service counter. With the documented reference and Block parameters, scheduling began at 4294967303, preserved that value and recovered from a rejected replacement plan. The two negative configurations change only the stamp's signature. Both compiled under strict warnings, returned Result::ok and produced an accepted tick without a reported failure.

| Probe | Required behavior | Actual owner observation |
|---|---|---|
| Default | Preserve absolute block | 4294967303 |
| COPY_OWNER | Reject binding by value | 0, update lost in a copy |
| SHORT_CLOCK | Reject 32-bit block argument | 7, high bits lost |

Entry::bind checks invocability. C++ allows an implicit owner copy and numeric conversion. The thunk then erases the original signature. A mutable capture cursor can lose every update. An absolute score or delayed audio reader can address the wrong interval after wrap. A large copyable owner can also incur unplanned stack and copy work. The probe deliberately supplies invalid signatures to test admission. Correctly typed providers passed.

**Requested change.** Check the declared function type at binding time. Require the documented Result, noexcept, owner reference for a free function and exact Block for a timed argument, retaining the no-argument member form. Apply the clock check to members too. Use C++17 signature constraints or static assertions with actionable diagnostics. Retain supported const member qualifications as appropriate. Test both negative builds as expected compile failures alongside successful D03R RR and free PB bindings. Once bound, Core sees only an address, thunk and cost. It cannot reconstruct the lost type. Per-provider wrappers would repeat the same check. This costs compile-time work only and needs no new fields, selector, per-call test or application API.

## 2. Remove the examples — pass

The header compiled in isolation. My executable used only D03R and its D02 and D01 dependencies plus standard headers. No consumer files, timer driver or application code. The pinned D04R-final 921ae0ce9ee519f2e130042d43241aa90c8d2fc8 and D05-final 1bc8258189cd4e65068630f8813f5276ddeab685 provide integration evidence. Neither is mandatory for a direct tick. The README describes the intended signatures accurately.

## 3. Coverage — inspection and limits

The draft analysis matrix and acceptance probes are the source for coverage beyond my diagnostic. I did not repeat the archived timing replay or run hardware.

* E01–03 and T01–03 own epoch, release and offline closure. R206 motivates preserving wide time. R214 distinguishes an over-budget return from a missed period. R284's cited 60013-cycle injected PB and 60099-cycle finish under 96000 illustrate why deferring RR can preserve the period. A stuck callback needs an independent supervisor.
* P01–07 and P21–22 compose ordered windows, taps and captured state. Budget D02 expansion and pending releases, D01 transfer lifetime and failure disposal before readers. P08–18 need actual lane, operator, history and helper bounds. P19–20 require verified interpreter paths. L01–08 calls are paid by callers.
* P23–24 and I01–11 require actual service cadence. Monitor publication or progress, not mere dispatch. Reserve HAL, DMA and IRQ work independently. Prove bus, bank, priority, SRAM and core assignments. R269 deferrals and R279 stalls preclude deriving a refill deadline from one accepted turn.
* Tracks and Rhythm require scene burst admission, 31/32 ordering, timed controls, choke and pinned generations. Preserve independent Tracks polyphony. Missing flips cut the affected lane. Pending work needs fallback and later drain without replay. V08 retains R200 repeated flips, sustained B through 24000 frames and compensated remote lead. No scheduler profile switch is needed.

## 4. Planner uniformity — budget checks pass

At synthetic 48 MHz and 48 kHz the period is 32000 cycles. The same preparation accepted PB 500 and RR 100 with service 300 and margin 100, then rejected PB 499 against the 500 entry while preserving the previous plan. A skipped release invoked no clock. At elapsed 31501 the pending service deferred. At 31500 it ran exactly once. One turn, one deferral, one completion block and five extra frames fit 101 frames and failed at 100. Cadence reported a missing due turn and a late success, then rearmed.

Keep PB sum, RR maximum, mandatory service and margin separate from spare cycles. Check provider rates, path eligibility, aliases behind distinct contexts, lead, D04R transitive bounds and hardware interference offline. A successful prepare alone cannot verify these. A synthetic clock tests arithmetic only.

## 5. Unused cost — pass

GCC 12.2.0 x86-64 measured Core 32, Plan 56, Entry 24 and optional Cadence 16 bytes. One PB with no turns used three clock reads. Granting one RR added two reads and one 24-byte entry. The empty turn list and cursor remain in the common layout. A separate PB-only driver would multiply planner variants for a small fixed saving. Keep the optional monitor external. Charge indirect calls, timer reads, report, stack, bindings and publication separately. Repeat on WASM, Pi, mobile and both Pico families before qualification.

## Local verification

From this review directory. Local verification covers the committed review bundle. The draft has no publication page.

~~~sh
root=labs/contract-design/contracts
tmp=$(mktemp -d)
mkdir -p "$tmp/D01/final" "$tmp/D02/final" "$tmp/D03R/final" "$tmp/D06/v1"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$root/D01/final/contract.hpp > "$tmp/D01/final/contract.hpp"
git show 29dfd601b3bfb0fe36403539b1da50f6165921b1:$root/D02/final/contract.hpp > "$tmp/D02/final/contract.hpp"
git show cdcf44caa919773c02e4480f445d1b9b5e8014ed:$root/D03R/final/contract.hpp > "$tmp/D03R/final/contract.hpp"
git show b574371077555f1b0df48c25df9560177d002b39:$root/D06/v1/contract.hpp > "$tmp/D06/v1/contract.hpp"
flags="-std=c++17 -Wall -Wextra -Werror -I$tmp"
echo '#include "D06/v1/contract.hpp"' | c++ $flags -x c++ -fsyntax-only -
for opt in '' -DCOPY_OWNER -DSHORT_CLOCK; do
  c++ $flags $opt client.cpp -o "$tmp/client" && "$tmp/client"
  echo status=$?
done
~~~

Observed silent include success and the following traces. Exit 45 is the probe's deliberate rejection at the owner equality check.

~~~text
expected=4294967303 seen=4294967303
reads=3/5 calls=1 core=32 plan=56 entry=24 cadence=16
status=0
expected=4294967303 seen=0
status=45
expected=4294967303 seen=7
status=45
~~~
