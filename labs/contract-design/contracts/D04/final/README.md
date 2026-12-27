# D04 · Switch a drum fill from dry to half level

The rim replaces the kick at frame 2. A stale release leaves the rim playing. An empty sample cuts it at frame 4. A later kick meets a missed sample at frame 8. Change the output cable while the first block plays and hear the second block through a half-level trim.

    owner turn   submit → start → external work → finish or fail → poll
    preparation  lookup + atHit → pinned clip plan
    block        D02 hits → D03 Sampler ┬→ dry ───────────┐
                                        └→ Gain(trim) ───┴→ selected path → pack
    control      request(1) ────────────── next boundary → wet

[Header](contract.hpp) · [Executable](examples.cpp) · [Decisions](DECISIONS.md) · [Checks and playback build](CHECKS.md)

## Run

Keep all three dependency headers in the following directories under the same contracts root. The D04 header includes D03, D03 includes D02 and D02 includes D01. The console client also uses standard C++ headers. From D04/v1 run

```sh
c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo
./demo
```

* [D03/final](../../D03/final/contract.hpp) 0620a6f305562ab0af654d2689dea2aded1c5a2c
* [D02/final](../../D02/final/contract.hpp) 29dfd601b3bfb0fe36403539b1da50f6165921b1
* [D01/final](../../D01/final/contract.hpp) 1849d20afadfa6b5a44754b4488567036c44d024

Debian GCC 12.2.0 on x86-64 returned zero

```text
Tracks dry 16384 wet 8192 off -4096 absent 0 late 0 busy 1
Rhythm dry 16384 wet 8192 off -4096 absent 0 late 0 busy 1
refused hidden 1 retired 0
queue 56 ticket 16 clip 16 packed 96
```

## From a knob to a block

This standalone boundary check exits zero. Save beside the header and compile with the same flags as the full client.

```cpp
#include "contract.hpp"
using namespace minimidi::calls;
int main() {
    Trim trim;
    Routes<2> routes;
    if (trim.set(16384)!=Status::ok) return 1;
    if (routes.request(1)!=Status::accepted || routes.current()!=0) return 2;
    return routes.boundary()==1 && trim.get()==16384 ? 0 : 3;
}
```

Use minimidi::calls. Construct Trim and Routes<2> once per owner. Validate both complete graph alternatives offline and pin them in index order. Plan 0 is dry. One selector can switch a whole stereo pair and its schedule together. The dry plan runs only Sampler. The wet plan adds stateless Gain. Never skip an effect with persistent tails without a separate state policy.

* Set 16384 for 0.5 in signed Q1.15. A negative value or 32768 fails without mutation. Read once before the Gain call. A same-owner read sees a successful set immediately. To coordinate multiple writers, order their actions before this snapshot. No implicit CC, recording or UI notification.
* Request plan 1 during block 0. The return is accepted, current still says 0 and a competing request returns busy. An invalid index never enters the queue. An unchanged choice with no pending edit returns ok. The engine calls boundary once at the start of block 1 before resolving ports. Use the returned index for all readers. Serialize across cores via a coherent snapshot. Cable edits add no fades, cleanup messages or replay.
* Pack the selected D01 Pcm into separate Packed24 storage. The caller supplies exactly 32 mono samples. The converter emits 96 little-endian bytes by zeroing the low byte and retaining both signed sample bytes. Thus +8192 becomes 00 00 20 and −4096 becomes 00 00 F0 in hex. No resampling, gain change or allocation. The destination is a wire staging object. Reserve two D01 cells if arena-backed, with private padding.

## A result that arrives later

Loads<2> names Queue<Byte, Clip, 2>. Keys are local prepared indices. Check the original selection against the prepared Kit count before narrowing to Byte. For example, 256 would silently become 0. Bind the exact immutable catalog generation to that queue session. A Clip describes pinned mono PCM16 storage in frames. lookup checks an index against a D03 Kit in constant work. Zero length means a declared absence. An undeclared key is invalid here, even though D03 playback can intentionally silence an out-of-bank key. Resolve stable identities, hashes and dependencies before this step.

1. Supply separate live Ticket storage per outstanding request. submit copies one descriptor and returns accepted. A queued, active or unread terminal slot consumes capacity. busy leaves inputs and ticket unchanged. Keep existing obligations, retry only on a later eligible turn if still useful. Never spin. exhausted refuses serial wrap. Drain and start a fresh session with no old tickets.
2. On the owner, reserve downstream space and start one FIFO request. idle changes nothing. Hand off the copied descriptor and echoed ticket. In the example the loader is simulated by looking up the rim first. The worker never calls into Queue. If launch fails with no access outstanding, fail the active ticket.
3. Return a completion to the same owner after worker access ends. Validate actual range, resource identity and device outcome before finish. Device errors use fail. Completions may reorder. Publish bytes before metadata through synchronized handoffs in both directions. Account for cache maintenance and DMA visibility. A timeout alone cannot release anything. Stop admission, drain or abort externally, confirm retirement and consume each result before destroying or reusing storage.
4. On a later turn poll once. pending preserves the output. ok copies the reply and frees the slot. failed frees the slot without data. Foreign, consumed or out-of-phase tickets return stale. Only echo issued tickets. A copied pointer does not extend an asset's lifetime. Retain the data until all jobs, history and transfers retire. Store no transient D01 pointer in a deferred descriptor.
5. For a scheduled sample, use atHit once at the plan cutoff instead of poll. Pass a fresh candidate clip. Every error, even stale, clears that destination. A malformed terminal reply is consumed as invalid. Pending translates into late. The ticket stays live for subsequent drain. A late result never replays the missed note. For both Circuit profiles the rim is ready, slot 2 is intentionally absent and slot 3 missed staging. The owner pins a fresh immutable kit before prepare. No asynchronous write can change the running kit. A full pool rejects the new request without issuing a ticket. Keep the kit and PCM pinned through D03 stop and every remaining reader and transfer.

## Shutdown and launch refusal

Outside PB, stop admission. A queued ticket cannot be failed directly. Call start in FIFO order and fail each unlaunched item. For active work wait outside the live path for confirmed quiescence. Drain terminal results with poll. With N queued items, N starts cost N² slot checks, plus N indexed failures and N consumptions. An extra idle probe costs N more checks. Retire the session before 32-bit serial exhaustion, about 33.1 days at 1500 accepted submissions per second.

The final example reserves a D01 receive in a future slot. The launch is refused before any worker touches it. After fail and poll the slot is still hidden. The owner calls complete with the transfer ticket and false, then advances and checks all 32 samples for silence. If submit itself refuses after a reservation, release that unlaunched reservation too. Transfer completion and queue consumption are separate obligations.

## Cost to the caller

Direct functions execute inside the calling PB or RR job. Scalar get/set, request, boundary, lookup, finish, fail and poll take constant work for the chosen record types. submit checks up to N slots, start checks N. The template accepts small trivial assignable value records. Include descriptor copies, initialization and alignment in planning. N is compile-time capacity, independent of MIDI window size. Zero capacity fails compilation. An accepted request has no implied completion deadline.

Per profile the client resolves one boundary and runs Sampler on each of two blocks. Only block 1 reads trim, runs Gain and calls pack. Reserve the wet maximum for either plan. A continuously transmitting configuration budgets two packs over two blocks. Inside Sampler charge a single pass over six events, up to six one-lane choke checks and 32 sample visits. Inside Gain charge 32 fixed scales including rounding and saturation. Add 32 packing iterations, 64 input bytes and 96 output bytes for conversion. Budget D02 construction separately if it runs live. The second render uses the same prepared events deliberately. No queue work occurs inside the frame loop.

For a service turn with one submission, one start and one completed hit, add at most four slot inspections for the two searches at N=2, indexed finish and atHit including its poll, copied records and external handoffs. Charge the real worker and any IRQ separately. To admit, multiply each exclusive linked bound by its maximum call count, include every transitive helper exactly once per invocation and add interference and scheduler margins. At 48 kHz all PB work shares 666.67 microseconds per block. No measured worst-case guarantee follows from these counts.

## Optional native import

Direct C++ calls need no export. For a shared trim provider define MINIMIDI_EXPORT_TRIM_V1 before including contract.hpp in exactly one provider translation unit. A C host with stdint.h can declare

```c
uint32_t minimidi_trim_set_v1(void *context, int32_t q15);
```

Pass a constructed, aligned Trim supplied by the matching provider. Zero means applied, 5 means invalid argument or null context. Bind symbol version, target ABI, context schema, code and lifetime offline. Wrong non-null pointers are outside this trusted interface. No C++ layouts cross by value. Choose direct linkage for hot paths. Freeze other native exports per actual import under D10. D04 supplies no dynamic registry or transport ABI.

## Listen to the cutoff

The [listening client](listen.cpp) uses longer synthetic drum sounds so each hit is audible. The 125 BPM loop places eight kicks and four rim hits on separate sixteenths. The rim slot comes from a one-request load queue. With on-time delivery disabled, atHit supplies silence. Finishing and draining the ticket later leaves the pinned kit unchanged. The kick keeps playing.

At 100% the route selects dry. Lower levels select a D03 fixed gain with D04 Trim at the block boundary. The C++ client renders 2880 blocks into two PCM16 planes at 48 kHz. JavaScript combines them at 0.32 master gain and loops a Web Audio buffer. Changes rebuild the plan and crossfade over 8 ms at the same bar position. Highlights follow the audio clock. Mute keeps time and Stop resets position. The HTML embeds WASM and JavaScript for offline listening.

The client simulates completion order. No production service, live file loading, graph solver, general parameter bank, script execution or hardware qualification.
