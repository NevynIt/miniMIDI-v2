# D03 planner review 1 — changes requested

Keep one Job boundary. The MIDI transformer, shared synth code, separate contexts and coalesced RR indicator worked together without adapters. The material gap is what a prepared graph does with a failed job's direct output.

## 1. Make failure handling usable with D01 (material)

Job::pb says publish only on ok. The README acknowledges partial output and says to discard it. With a direct D01 binding there is no commit operation to withhold. I extended the client after reading the example's exhaustion fixture. After 1285 × 51 unmatched attacks the next attack at offset 31 faults. The owner can still read 512 at frame 30 and zero at 31 in the future slot. RR returns stopped. Advancing the clock will expose this same partial interval to a delayed tap. Skipping only the immediate mixer leaves the problem intact. An invalid call can similarly leave a previous destination untouched.

**Requested edit.** State beside pb that failure does not roll back storage. Specify one portable owner rule for these probes. Before any subsequent reader or transfer, replace each exclusively owned failed output with its empty value (Pcm{} or MidiWindow::clear), or suppress every dependent use through retirement, including delayed reads. Admit in-place writes only after the last consumer needing the original. If the original must survive failure, plan a separate destination. Keep fail-stop cleanup for partial state and release obligations. Distinguish invalid binding from a successful empty block and RR idle. Never retry a partially processed PB as though its events were unconsumed.

Extend the existing exhaustion example to fault late into a D01 future slot, apply the documented owner policy and check silence after advance. The client here inspects the damage before cleanup. No general scheduler, rollback or mandatory success-path copy needed. A PCM fallback costs one 64-byte clear per affected output and MIDI needs a count reset. Charge the fault path or prove safe suppression. This matters for R234-style destination changes and R225-style release protection.

## 2. State the provider requirements at Job (important for usability)

The header names Setup, Ports, work, valid, process and step. It leaves some requirements implicit in the probes. Specify once that Setup is value-initializable and copy-assignable, Processor is value-initializable and assignable from a fresh value, stop clears Setup but retains state storage, and no retained state may access retired assets. Explain that prepare resets state, Ports expire at return, the owner supplies one coherent block in order, and PB and RR serialize. Document which results a provider may return, including whether invalid must precede all mutation. A processor that advances phase before rejecting a bad output would otherwise behave differently on corrected input. Use the same rule for typed and C entry points. This requires comments and a negative test, no fields or new ABI. Avoid copying large persistent buffers through Setup. Budget reset temporaries while stopped, especially for R265-size histories.

## 3. Keep workload selection static (minor)

Work has six counts and a rate. Keep the four arities for wiring, voices as a capacity including sample heads, and rate for matching prepared tables. Clarify whether rrSteps counts work inside one step or calls per service turn. Job::rr treats any positive number as one call. If only presence is intended, prefer a boolean or constrain values to 0/1. This avoids two planners pricing the same provider differently. No extra dispatch. Keep the rate tied to the selected profile since tuned assumes 48000. Reject mismatches offline.

Identical Gain work and Insert ports can produce different PCM at negative half steps. Retain the selected arithmetic in offline provider identity and replay evidence. No per-window tag or automatic conversion. Document exact alias permission alongside Mixer and Gain and separate-only output beside LimitVelocity. Otherwise conservative planners must allocate avoidable scratch. C pointers require trusted matching constructed objects and schemas. The macro supplies linkage only.

## Admission and evidence

* The two mono jobs shared a table and code while channel 1 stayed silent. The manager paired the old off with the stolen attack. The surviving note released in the next block. The test uses a constant waveform to isolate amplitude and ownership. The draft's square wave adds phase coverage. Its three solo jobs use pre-separated inputs. Matching 32 nonsaturating frames does not establish interchangeable allocation, routing or clipping under steals.
* On this host three solo Jobs cost 864 bytes versus 312 for the trio before mixers and routing. Count one shared 320-byte table. The draft's Arm figures differ. One batch saves dispatch and ledgers. Every voice still runs. For N=3 the matrix's loose 996 slot visits include quadratic pedal and tail rank work. Carry the bound, full 51-event input, stack, SRAM helpers and selected image into admission. R245/R246 graph and partial counts cannot be inferred from voices. Work describes dimensions only.
* Keep the FIFO ledger for the R229-style policy, separate from Voice. R249 layering may allocate multiple slots per hit. Charge that expansion explicitly. No universal manager, private MIDI capacities or additional driver dependency. The lamp coalesces display state only. The draft demonstrates full-TX retry. Never apply that policy to releases.
* Tracks and Rhythm use the same sampler entry for retrigger, flip, stale off, missing sample, choke and timed CC7. The independent chord survives. The mixed chord is a previously rendered D01 block. This demonstrates storage isolation and mixing. V08 still needs live sustained polyphony, R200 timing through 24000 frames, missing flips and compensated remote replay. Repeat steals and fault isolation in V02/V03 on desktop/WASM, Pi, mobile and RP2040/RP2350 as applicable. Host execution provides no physical timing, concurrent service or playback qualification.

## Reproduction

From the review directory, Debian GCC 12.2.0 and standard headers. I ran the independent wiring client before opening the examples or research, then added the late-fault check and reran. Both executables exited zero. The invalid channel 16 failed preparation. D02-final traces through the two approved second reviews to D02-refine. D01-final is the same dependency used by that chain.

~~~sh
root=labs/contract-design/contracts
tmp=$(mktemp -d)
mkdir -p "$tmp/D01/final" "$tmp/D02/final" "$tmp/D03/v1"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$root/D01/final/contract.hpp > "$tmp/D01/final/contract.hpp"
git show 29dfd601b3bfb0fe36403539b1da50f6165921b1:$root/D02/final/contract.hpp > "$tmp/D02/final/contract.hpp"
pin=0b3c2bcbce21f22eaf976d13cffb15686d3ae8d3
git show "$pin:$root/D03/v1/contract.hpp" > "$tmp/D03/v1/contract.hpp"
c++ -std=c++17 -Wall -Wextra -Werror -I"$tmp" client.cpp -o "$tmp/client" && "$tmp/client"
git show "$pin:$root/D03/v1/examples.cpp" > "$tmp/D03/v1/examples.cpp"
(cd "$tmp/D03/v1" && c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo && ./demo)
~~~

~~~text
invalid=1 attack=512 afterOldOff=512 peer=0 light=1
release=512,256,0 monoBytes=288 threeBytes=312
fault slot frames 30/31=512/0 stopped=1
solo 4096 stolen 2048 pedal 2048 tail 1024 end 0
trio 6144 velocity 63
matched 32 frames; mono 288 trio 312 table 320 bytes
Tracks retrigger 1100 flip 2100 CC 1100 missing 100 choke 2100 bus 3622
Rhythm retrigger 1100 flip 2100 CC 1100 missing 100 choke 2100 bus 3622
lamp 1 fixed half 0 float half -1
~~~
