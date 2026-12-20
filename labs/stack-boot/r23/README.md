# R23 · Lose an effect and keep playing

**C withdrew during C5. B played all 24 attacks and releases.** On A, switching to the three-slot delayed dry copy preserved every underlying synth sample. Resetting the effect lost its pending repeats. The longest digital silence around recovery grew from 1,477 to 6,527 frames (30.77 to 135.98 ms). That silence starts at frame 54,849 during a rest in the dry part. No speaker or headphone path was enabled.

[Physical run and release](handback.txt) · [Policy](recovery.hpp) · [Native checks](test.cpp) · [Independent reconstruction](verify.py)

## Replay offline

Run `bash labs/stack-boot/r23/check.sh` from the checkout root with g++, Python 3, CMake, Ninja, Arm GCC and PICO_SDK_PATH. This runs the model, checks all 7,500 clean slot peaks against [R02](../../audio-buffers/docs/results/README.md), reconstructs the captured window from R02's four-channel +2 render and builds both no-flash images. No hardware commands. The physical session script is specific to the now released assignment.

The fixture uses R02 79af7e0 Switchback, wire checks, schedule, synth and 9/16 echo. R22 3213e96081f2 supplied the SRAM runner, transport and silent return procedure. R22 stopped C until another take. Here the serializer and receivers keep clock lock during withdrawal. Only C's effect state resets and its GP6 driver releases. This tests a cooperative loss on one dedicated lane. It cannot establish safety for an uncontrolled reboot, missing clock or two writers sharing a pin.

## Physical RP2040 trace

120 MHz, 48 kHz mono PCM16, 32 frames per slot. Zero-based wire time. Each peer reads k during k+1 for k+3. A retains B for that same extra hop. A new dry attack therefore still arrives in the selected mix six slots after the score event.

| Slot | Observation |
|---:|---|
| 1400 | First invalid D2. A takes aligned dry immediately. Cut step 98 PCM counts, identical to clean. |
| 1620 | A sends a checked epoch 2 grant for C on D0 with future return 1632. Channel 0 rows 24–26 carry epoch, role and boundary. |
| 1632 | First valid D2 with epoch 2. A counted 232 missing slots, 7,424 frames or 154.67 ms. |
| 1725 | A selects wet at the planned slot boundary after 325 dry slots (216.67 ms). The fresh delay still contains silence at its read head. |
| 2007 | First fresh repeat at frame 64,224, exactly 375 slots after return. No abandoned history replayed. |

C forced GP6 output enable low after processing the first invalid block and restored it during the final invalid block. OETOPAD read high before, low on 230 consecutive polls and high after. These are register samples, without sub-slot electrical timing. The scheduled grant and cut are fixture inputs. C requires matching role, epoch, checksum and boundary. A checks epoch on return. A stale grant in simulation kept C out for the remaining 6,100 slots.

A retained slots [600,2700) in SRAM. All 67,200 frames matched the model and the separate R02 reconstruction byte for byte. The window contains every changed frame predicted by the model. Relative to uninterrupted wet, 11,448 samples changed, including 4,495 zeros where clean wet was nonzero. Relative to aligned dry from cut until the first fresh repeat, zero samples changed. Silence statistics scan slots [1400,2100). Physical evidence covers one take. All boards completed 7,500 slots with zero late sends or PIO flags. Peak jobs A/B/C were 111/192/83 µs against 666.67 µs.

## Losing B instead · simulation only

The same withdrawal cuts held C5 (72), skips its release at 1490 and misses D5 (74) at 1537. The later D5 release arrives with no matching voice. No chase, retry or synthetic release. B processed 23 attacks and 23 release messages with zero held at end. Epoch 2 can accept new work, but the next attack waits for F4 at 1912. D1 has 16,480 silent frames (343.33 ms) from frame 44,800 until 61,280. C keeps its existing tails. The longest uninterrupted zero run in the mixed recovery interval is 4,480 frames (93.33 ms) from 44,896. A dry route alone cannot replace a missing instrument.

## Memory and return

RP2040 ELF text + data + BSS totals 224,612 bytes including the 134,400-byte window. RP2350 Cortex-M33 builds a pin-free three-peer model at 138,456 bytes before capture. The stock 520 KiB budget fits that model and window. With the planned 8 MiB bank, another 345,600 bytes would retain all five seconds. The capacity test leaves the hot path internal. No RP2350 timing, external memory or contention measurement. No flash storage or SD required by the trial.

At 22:33:16 UTC on 19 December 2026 the silent 01604f693d9d images matched all 49,152 bytes per board, heartbeats advanced, GP18–20 and both PIOs were idle, C inventory matched and probe E6625887D3712437 was deselected with UART bridges off. The unchanged installed power and wiring followed the bench handback. No electrical load measurements, power changes, local audio, USB audio, microphones, user media or flash writes. Private comparison files deleted.
