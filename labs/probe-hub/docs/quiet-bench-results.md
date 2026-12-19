# Bench notebook · 19 December 2026

[Live controls](https://ai.dweomyr.it/minimidi/probe-hub/) · [Run the experiments](../experiments/README.md) · [Test plan](quiet-bench-plan.md) · [Wiring](bench-map.html) · [Handback](../../environment/BENCH.md)

The installed RP2040-Zero programmed and verified **all three YDs**. A and C both hosted real USB hubs. At 48 kHz all three boards sent and received inter-board traffic while the USB tests ran. The most useful failures were a return-path sampling error, a VIA hub descriptor request and a locked SD card.

**Both speaker paths stayed idle.** A and C GP18–20 were unused. A’s microphone shares amplifier clocks and was deferred. B’s microphone test kept statistics only. The operator allowed USB duplex on the separate TX USB Audio adapter with empty analog jacks. Only digital zeros went out. Incoming packet contents were discarded. No browser operation exposes sound, audio capture, SWD, reset, storage or arbitrary commands.

## Probe and control plane

1. **UART and SWD together.** Three simultaneous 115200 baud links ran at 300 numbered 32-byte packets per second per board. Three 20 s phases delivered every one of 54,000 replies with the expected UID and checksum, zero duplicates, gaps, UART errors or overflows. Requested SWD rates describe OpenOCD settings. The clock was not measured with a scope. [Raw counts](results/stress.jsonl)

   | B flash comparisons | Status queries | p99 | Worst |
   | --- | ---: | ---: | ---: |
   | None | 200 | 8.110 ms | 10.077 ms |
   | 8/8 at 1 MHz | 199 | 9.014 ms | 9.869 ms |
   | 8/8 at 3 MHz | 200 | 9.250 ms | 14.940 ms |

   The earlier isolated [B flash read failure](verification.md#three-yd-reachability) remains unexplained. A separate failure appeared with A’s native composite USB device active. OpenOCD 0.12.0 sometimes exited with signal 11 after its completion marker. Soft-disconnecting only A’s temporary USB device restored clean exits. Treat any abnormal exit as a failed operation. Rediscover before retrying.

2. **Recovery.** B acknowledged reboot, answered again after about 293 ms, acknowledged BOOTSEL and went silent. An SWD reset brought it back with the same UID. A and C answered at the surrounding checkpoints. Both peers kept their boot counts. B’s boot count advanced twice and its cumulative probe UART error count increased by two around resets. Discard startup fragments before the first identity read. Full readback and subsequent UART identity checks also passed on distinct test builds. [Recovery](results/recover-b.log) · [A and B builds](results/ports.log) · [C builds](results/sof.log)

3. **Visible controls.** B’s I²C0 OLED acknowledged 0x3C and rendered 128×64 test patterns. The camera showed the B42 tag, border and MIDI tag. GP14 accepted a single dim GRB pixel. Sampled red positions from 0 through 21 moved from camera right toward the left. No change was visible for 22 or 23. The operator UI limits selection to 0–21. A cached command, an ACK and a fresh optical change are separate evidence. [Pixel positions](results/pixels.log) · [Camera procedure](../../environment/WEBCAM.md#verify-a-visible-output)

4. **I²C discovery.** A read 16 ASCII UID bytes from each of B at 0x31 and C at 0x32, 100/100 at each of 50 and 100 kHz using the installed GP2/3 wiring and internal pulls. Worst reads were 3.416 ms and 1.718 ms respectively. During a reboot, B missed 17 of 300 reads at 50 kHz, returned after 65.577 ms from the first miss and never reported a wrong UID. C answered 300/300. This tests the installed bus at these speeds. Rise time, other wiring and 400 kHz remain unmeasured. [Bus log](results/i2c.log)

## Storage and local audio

5. **Replace the microSD for the next storage run.** A completed SDHC initialization, OCR `c0ff8000`, and read the CSD identifying 15,564,800 × 512 bytes (7.97 GB). The first CMD17 on LBA 0 returned `04` across the tested 0.4–10 MHz range. CMD13 returned `0001`, consistent with the card lock bit in the [SD specification, §4.3.7.3 and SPI R2](https://www.sdcard.org/cms/wp-content/themes/sdcard-org/dl.php?f=Part1_Physical_Layer_Simplified_Specification_Ver7.10.pdf). The authorized destructive erase attempts did not restore access. The first outlasted the host timeout. The later status was `0003`, then `0001` after reinitialization. **Existing data may be gone.** No password attempts. No throughput, write tail latency, filesystem or durable replay claims. The benchmark now stops on status errors. RAM replay exercised the event checks independently. [Card responses](results/card-status.log) · [Initial trials](results/storage-mic.log)

6. **B microphone.** Five seconds with the meter off and another five with it on each yielded 239,999 left samples, varying signal, zero nonzero right samples, zero clipping and zero dropped samples. The mean absolute value was 22 in the upper 16 bits. The maximum queue rose from 2 to 342 samples with the OLED meter, about 7.1 ms at 48 kHz. A fresh camera view showed MIC during the second capture and clearing afterward. No acoustic calibration or stored recording. [Mic and meter counters](results/storage-mic.log)

## Audio Buffers and Sequencer

7. **TDM.** A generated GP8 bit clock and GP9 frame sync. GP4, GP5 and GP6 each had one writer. GP7 stayed unused. Each frame carries eight 32-bit words. 4 and 24 kHz worked initially. At 48 kHz every return frame at A failed the original check. B and C both received A cleanly. Adding two PIO cycles after the rising-edge wait in [listen](../experiments/transport.pio) moved sampling by 16.7 ns at a 120 MHz system clock. This cleared the errors at nominal 32, 44.1 and 48 kHz. The 48 kHz setting gives a 12.288 MHz bit clock. Single-lane runs and a full minute with all six paths then passed. Timing margins still need instrumented measurement. [Failure](results/first-sweep.log) · [Retimed](results/delayed.log) · [Lane masks and 60 s](results/lanes.log)

8. **Payload and deadlines.** The endurance payload repeats every 32 frames. Each transmitter sends a lane and sequence marker, packed stereo ramp, MIDI message slot, status, test words and CRC. Each receiver checks all eight words against the reference and tracks sequence, DMA backlog, PIO stalls and lost frames. A repeating pattern alone cannot prove application deadlines. The separate [timestamp test](../experiments/stamps.hpp) inserts A’s absolute frame number. B and C must echo the received stamp and event at a programmed frame offset while continuing their own stream. The receiver rejects stale echoes and counts broken note order. The offset is a scheduling deadline.

9. **Fault handling.** Followers return their pins to inputs after 20 ms without previously active clocks. With a deliberate 30 ms pause, stop to full host rearm took 54.33 ms. The earliest B restart query failed. With a 400 ms settling wait, restart to full host rearm took 465.67 ms. Frames from the missing peer were invalid until rearm. Invalidate that lane and the corresponding held notes immediately. Resume on a new synchronized boundary. These are host-driven tests, with no autonomous reassignment. [Early query](results/early-restart.log) · [Recovery](results/recovery.log)

10. **Silent phrase.** A captured 2,048 frames of C’s traffic starting at note-on. Replay checked each PCM word and event, yielding PCM hash `0f8ff5c5`, 64 note-ons, 64 releases, 384 controllers and no held note. B showed BEAT and moved a green pixel every half second. The phrase is a deterministic stress pattern in SRAM. SD persistence and live musical input remain open.

11. **Concurrent run.** TDM runs continuously. The LED moves on B while USB MIDI, display, RAM replay, UART checks and USB ISO occur in bursts. A starts the frame clock after both followers are listening. The host runner received SIGTERM around minute ten. The probe lock was recovered, the three active UART bridges were released and the same running boards were rechecked. Their counters advanced without a new arm or boot. The next burst ran 52 s after the preceding one. [Full chronological log](results/soak.log)

## USB, surfaces and host drivers

12. **PC to A.** The temporary `cafe:40b1` device at path 5-1 exposed CDC and USB MIDI. The Linux client verified A’s UID and compared 500 three-event phrases. All 1,500 events matched. The phrase round-trip p99 was 0.301 ms and maximum 0.303 ms in this isolated trial. These timings include the host. [PC results](results/dual.log) · [RawMIDI test](../experiments/pc.py)

13. **A through the black hub to B.** Native USB first, then PIO USB on GP16 D+ and GP17 D− using DMA 7. The VIA 2109:2822 hub showed port 3 connected with a pending change. The stack had a zero port count. A direct hub descriptor request with `wValue=0x2900` returned four ports. A [build-local change](../experiments/CMakeLists.txt) requests descriptor type 0x29 for GET_DESCRIPTOR only. B then mounted as `cafe:40b2` at port 3, status `0103/0000`. The first 100 and all 1,000 packets after B’s soft reconnect matched. The latter maximum was 2.039 ms. Start A’s device first and give it two seconds to settle. The two MIDI echo paths are independent. [Discovery and loopback](results/ports.log)

14. **C through the powered hub.** Two Realtek 0bda:5411 controllers appeared at addresses 7 and 8. Address 8 was behind port 1 on address 7. Use descriptors on each boot. Addresses may change. The builder reported no upstream VBUS feed from C’s VIN and prior GridPico operation without it. This exact assembly worked without a VIN–VOUT bridge. USB success does not measure port protection, current headroom or reverse voltage. Keep the existing common ground and separate supplies. [Power notes](yd-rp2040-usb-power.md) · [Descriptors](results/native.log) · [Product queries](results/apc.log)

   | Physical path in this run | Device | What worked |
   | --- | --- | --- |
   | 7.2 | TX USB Audio · 001f:0b21 · 0100 | UAC1, 48 kHz PCM16. Stereo EP 03 OUT, mono EP 83 IN. |
   | 8.4 | Second RP2040-Zero · cafe:4052 · 0100 | Product string miniMIDI Studio. MIDI with two cables, CDC, audio and storage descriptors. No firmware changes or application transactions. |
   | 7.4 | APC Key 25 mk2 · 09e8:004e · 0522 | MIDI interface 1, bulk OUT EP 01, cable 1. LED packet `19 96 pad 15` in hex for green. Velocity zero clears. |

   On C an early automatic MIDI receive path halted in the RP2040 host driver. SWD showed `bufctrl_write32` during EPX submission with an already available buffer. After recovery the experiment opened only the identified APC OUT endpoint, following GridPico’s LED convention. The camera showed green pad 0 at lower right at 01:09:55 UTC, pad 7 upper right at 01:09:59, then both clear at 01:10:04. Some warm starts stopped between the device and configuration descriptors. Detect absence and avoid sending. Physical keys, knobs, pad input and a reliable shared host scheduler still need work.

   **USB audio timing.** An early 5 s run missed seven input transfers. Its missing-frame arithmetic also counted a duplicate as a 2,047-frame gap. Separating duplicates revealed 20 repeats and 20 missing frames in another run. Keep SOF enabled during transfers, allow a 20 ms warm-up, sample the frame number 6 µs after SOF and start IN around 220 µs into the frame. The revised tests delivered 1,000/1,000 packets in each single direction, then 3,000/3,000 each way in duplex. The adapter returned 96 bytes per millisecond and accepted 192. Alternate settings returned to idle. The timing workaround adapts the sibling [USB experiment](../../usb-descriptors/usb-host/iso.c) for this controller and device. It establishes packet delivery only. [Initial](results/iso.log) · [Repeated SOFs](results/mixed.log) · [Retimed](results/sof.log)
