# R119 · Audio Buffers and integration

Take [workers.hpp](workers.hpp) on Bravo and Charlie and [alpha.hpp](alpha.hpp) on Alpha. The integration already owns the APC Live player. Keep one player, one bus, one control owner and one final protected output.

**Pins for this build** are Audio Buffers R120 `a651c54991da` and Patchbay R117 `8824ebaa0cff`. Put `labs/audio-buffers/r120`, `labs/patchbay/r117` and `labs/dsp-vm/r119` on the include path. The adapters require C++17. The rehearsal uses APC Live `3e51dc1857a7` with C++20. [prepare.sh](prepare.sh) extracts all inputs by revision without looking at the panel.

## One callback per worker

The minimal ABI is `void reset()` and `bool process48(const r120::Work&, r120::Stereo&)`. Keep one instance per lane in static SRAM. Use the checked adapter below in the existing R120 callback. Substitute Charlie on C.

```cpp
// Before the run
static r119::Endpoint<r119::Bravo> node;

// Inside the controller's callback for completed block k.
// ia, ib and ic are validated r120::Input snapshots for k.
// tx was begun once for the approved local peer at k+3.
if (!gate.allow(plan, ia, ib, ic)) {
    node.reset();
    // Latch global Panic and discard queued output in the owner.
} else if (approved && !node.publish(plan, k, ia, tx)) {
    // Leave Main absent for this block. Do not copy the last return.
}
// Other clients may fill their own fields. Seal the wire once, last.
```

- **Admission first.** Supply verified generations, a fresh run and epoch. Use R117's actual observed boots, total measured Cost, reservations and unanimous applied state. Reset on withdrawal or rebind. Select `node.worker.setRoom(state.live.room)` on C at the approved boundary. Never derive approval from the signal or a readback. The fixture pre-agrees a single diagnostic plan using simulated boots and costs. Its fixedCue and testFit belong solely to the fixture. The separate [vote test](boundaries.cpp) exercises real slot 12 prepare and vote records with explicit simulated delivery of the approved snapshot. It also loses a vote. On-panel simultaneous delivery remains open.
- **Clock and data.** A owns GP8/9 and GP4. B writes GP6 and C writes GP5. All use interleaved signed PCM16 at 48 kHz, 48 stereo frames per block. A source number k becomes a B/C Main pair 2/3 with origin k in transmission k+3. Keep the offset unchanged. 144 frames is the alignment delay. The musical echo delay is extra. D keeps its own job and never transmits TDM. Bridge 6/7 and computer events 11 keep the transmission number. Neither worker owns them.
- **Bravo.** Forward only the notes chosen for doubling to Notes 10. Supply a valid empty batch every quiet block. Send release, sustain, CC120 and CC123 on the same alias, session and channel. Use monotonic nonzero sessions per alias. Retire a disconnected alias through the owner's cleanup before reuse. Lost input or a jump in the loss counter clears the octave to silence orphaned notes. Four voices, eight ordered events per block. Existing keys retrigger, free slots precede release, pedal holds and held keys, oldest first. MIDI 127 stays on A because doubling exceeds Nyquist.
- **Charlie.** Send 4/5 is A's stereo dry scaled by send/127. A valid zero advances the tail. A missing input resets history. Only wet leaves C. Same-side half level then opposite-side quarter level, signed division toward zero. Room 0 uses frames 6000 and 12000. Room 1 uses 9000 and 18000. No regeneration. Ring reset touches only indices.

## Alpha

1. Keep a single `r119::Alpha` and `r119::Output`. Check the gate on all lanes before any mixing. On Panic clear pending output, call `alpha.reset()`, `rack.panic()` and reset the workers. Require a deliberate new Play and grant.
2. Keep the local pre-master dry. Prime k = 0, 1, 2. At poll(k), call `alpha.receive(rack, plan, k, ib, ic, out, muteMask)` with the approved receive state. It matches the dry saved for k−3. Optional mask bits B=2 and C=4 mute returns independently. `out.bravo` and `out.charlie` are raw validated stems before faders. Main and Print already include voice and wet gains. Apply master and protection once downstream. A D answer, if supplied, must already be aligned and tagged for the local mix according to R117.
3. Render the next source block n = k+3 and call `alpha.publish(stateForN, planForN, n, dry, notes, tx)` before sealing the A wire. Reserve Main, Send and Notes for this producer. The eight-block queue holds the pending dry even across an A receive gap. Do not feed the delayed mixer send back to C. A future change must use the correct state for each boundary. Never stamp old input as a new return.
4. A bad or absent return contributes zero only for its block. Reboot is different. Call `rack.observe` on changed boots, disarm that stem and require fresh approval. At a new revision reject in-flight old returns and origins before the boundary. Keep the local dry running. R119 tests both B and C restarts and the three-block refill.

## Placement

The [link table](results/placement.csv) comes from GCC Arm 12.2.1 Release at 120 MHz. Bytes include R120 PIO/DMA and the role console. The main SRAM span includes vector and alignment gaps. Free excludes the 2 KiB heap reservation and both scratch banks, including the 4 KiB guarded stack. Largest frame is a single compiler-reported function in the station translation unit. Actual nested stack, interrupt load, USB traffic and timing require measurements.

| Role | Flash span | Main SRAM through BSS | Main SRAM left | Station within SRAM | Largest frame |
|---|---:|---:|---:|---:|---:|
| A · M33 | 109056 | 203280 | 318960 | 150960 | 1080 |
| B · M0+ | 36668 | 52264 | 207832 | 1788 | 576 |
| C · M0+ | 50468 | 125200 | 134896 | 72156 | 664 |

All three include the same 40960-byte bus. Use PIO1 SM0–3 and DMA0–3 with R120 alone. The ring requires 8192-byte alignment. The standalone worker objects cost 1652 bytes on B and 72020 on C. The checked Endpoint objects use 1676 and 72044 bytes respectively. Both bare declarations link into BSS on M0+. Keep initialized settings separate so the 72000-byte history stays out of the flash image. A's queue and scratch cost 1856 bytes plus Output. The linked A includes the live music core and flash attacks. These totals exclude APC USB host, external USB audio, display, SD and D service.

**Admission budget** at 120 MHz is 90000 cycles for total service, reserving 30000 cycles for scheduling margin. Start with a provisional cap of 30000 cycles (250 µs) for either worker DSP, leaving 60000 for transport and other clients. This cap is an allocation to test. No physical timing was measured. Check R120 service ≤750 µs, age <1000 µs, masked copy <50 µs, zero late, misses and flags, and at least 32 KiB unallocated runtime headroom on A and 16 KiB on B/C. Include contention before enabling more work. For a missed deadline retain dry and refuse the optional layer.

## Offline reference

From `labs/dsp-vm` run `bash r119/check.sh`, `bash r119/arm.sh` and `python3 r119/costs.py`. The Arm script builds three silent diagnostic images. The R120 watchdog, identity check, recovery shell and explicit arm remain. No amplifier, host, SD, D image or I²C job. Never deploy a link study as the complete concert.

For a separately authorized digital comparison the fixed diagnostic reference is run 1, 5103 blocks, through the final aligned frame. Expect zero rejects, drops and clips. Compare [fixture.txt](results/fixture.txt) for lane digests and Alpha's mixed checksum. Other run IDs change lane digests. The five-second aligned master starts at receive block 103. Its PCM16LE CRC-32 is **23a41d5d**. Expect 30 sampled attacks, nine doubled notes, three peak octave voices and zero steals. The [stems](results/stems.csv) use zero-based stereo frames at 48 kHz. The [optional drum differences](results/tail.csv) use mono frames at the same rate. See [the musical comparison](README.md) for return loss versus source loss.

No panel was accessed. No authority for hardware or for audible output accompanies these files.
