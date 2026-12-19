# Learning the three-board miniMIDI bench

The [first physical checks](verification.md#three-yd-reachability) established that A, B and C run the same image and answer independently. The next question is whether they can **work together, keep time and recover without someone at the bench**.

**No speakers until Jill explicitly enables them.** Leave both MAX98357A paths idle, including GP18–20 on A and C. A’s microphone shares its clocks with the amplifier, so defer that mic too. Use B’s independent microphone and synthetic samples. The only USB audio exception is the later authorized test of the empty TX USB Audio adapter on C, sending zeros and immediately discarding incoming samples. For resets, follow the [amplifier precautions](bench-build.md#bring-up-and-test-coverage) and use B first. Skip any step that could energize an amplifier.

See the [measured results](quiet-bench-results.md) and [local runner](../experiments/README.md) for what worked, failures and handback.

## First experiments

| Question | Experiment | Evidence to collect |
|---|---|---|
| 1. Can we trust the probe under load? | Run numbered, checksummed frames on all three UARTs together. Repeat SWD reads of B during traffic at requested 1 and 3 MHz. | Compare gaps, corrupt replies, wrong UIDs and SWD failures with the idle baseline. Investigate B’s earlier failed read. |
| 2. Can we recover remotely? | Reboot B by UART, then try BOOTSEL and recover by SWD. Load a distinct test build, read it back and check the new build over UART. Keep A and C answering. | B returns with its original UID and a new boot count. Check peer sequences and boot counts throughout. |
| 3. What can we actually see? | On B’s local bus, try OLED addresses 0x3C and 0x3D. Draw a border and a large run number, invert, clear. Walk one dim red, green and blue pixel along the strip. | Check clipping, orientation, visible pixel range and colour order. Pair each UART tag with two [fresh camera frames](../../environment/WEBCAM.md#verify-a-visible-output) per state. Retain observations only. |
| 4. Can A discover its neighbours? | Have A read B at 0x31 and C at 0x32 over GP2/3 using the installed internal pulls. Try 50 and 100 kHz. Restart B during polling. | Match full UIDs to the probe. Count timeouts and measure rejoin time. Check C stays responsive. |
| 5. How long can the card stall? | Use a scratch file on A’s microSD. Write deterministic blocks, flush, remount, read and compare. Vary block size and flush interval. | Record throughput, 99th percentile and worst write delays. At 48 kHz stereo PCM16, every 10 ms stall queues 1,920 bytes. Size the buffer from the measurements. |
| 6. Can B acquire samples reliably? | Run B’s mic at 48 kHz and show a level meter on its OLED. Compare display off and on. | Count missing samples, clipping, stuck values and overruns. Keep statistics only. Discard microphone samples. |

## Make the boards work together

| Question | Experiment | Evidence to collect |
|---|---|---|
| 7. Which TDM rates work on this wiring? | A supplies GP8/9 clocks. Enable A on D0, B on D1 and C on D2 individually, then together. Keep D3 open. Start slow and work toward 48 kHz × 8 × 32 bits. | At each rate compare known words on all six directed paths. Count alignment errors, gaps and CRC failures. Report the fastest clean setting and test duration. |
| 8. Can audio and MIDI share the link? | Interleave synthetic PCM with numbered MIDI notes, releases, controller bursts and health messages. Return timestamps in A’s frame count. | Measure delivery in frames, queue depth, missed audio deadlines and unmatched notes. Compare idle and busy runs. |
| 9. What happens when a board disappears? | Stop A’s frame clock in firmware, restart it, then restart B separately. Require a fresh frame boundary and lane assignment before transmitting again. | Measure lost frames and resynchronization time. Check for duplicate events and stale samples. |
| 10. Can we run a silent instrument? | C generates a repeatable MIDI phrase. A logs it and synthetic PCM to the card. B shows the beat and moves a dim pixel. Replay the log digitally. | Match event counts, sample checksums and visible beat markers. Repeat with SD writes, display updates and UART load enabled one at a time to isolate bottlenecks. |
| 11. Does it stay reliable? | Run the last stable combination for 30 minutes, then longer if clean. | Log frame counts, worst service times, buffer levels, resets and clock drift by board. Preserve the first failure and repeat the smallest failing case. |

## USB experiments

12. **PC ↔ A.** Exercise USB MIDI and a status console while SWD and UART stay available. Send a fixed phrase from the PC, echo it and compare events and timing.
13. **A → black hub → B.** Once the [black hub power checks](bench-build.md#a-hosts-b-through-the-black-hub) pass, try PIO USB discovery, MIDI loopback and B reconnect. Compare TDM performance with USB idle and busy.
14. **C → powered hub.** After [upstream VBUS and isolation](bench-build.md#c-hosts-the-powered-hub) are verified, identify the headset adapter, second Zero and APC separately. Inspect audio descriptors with playback closed. Try a version query to the Zero and model-specific pad feedback on the APC. Save physical key, pad and knob input tests for a person.

## Handoff

Before any write, check the [assigned probe, slot, UID and pin map](../../environment/BENCH.md). Keep the probe as the recovery path. Start with the smallest independent experiments. If one fails, capture the failing conditions and continue unrelated tests. A full card wipe is available if a filesystem experiment needs it.

Record each build, test length, observed limits and any skipped checks. Clear visual outputs, restore the verified YD fixture on changed targets when safe, recheck all three identities, disable UART bridges and deselect SWD. Report anything that could not be restored.
