# R37 · Three wires, one lane

[Explore the live replay](https://ai.dweomyr.it/minimidi/audio-buffers/#r37) · [Slot trace](results/trace.csv.gz) · [Channel maps](results/maps.csv) · [Board reports](results/stats.json) · [Handback](results/handback.txt)

**Three physical YD-RP2040s reconstructed the same 16-channel stream for five seconds.** Each received all three wires, including its own. Seven new maps took effect on schedule, one stale grant was rejected and C missed exactly its planned 232 slots. All 22,500 board records matched the expected channel and PCM checksums. Eight complete slots on each board also matched byte for byte. No late publications or unexpected frame losses were observed.

**Keep the data wires separate.** A logical word from one writer says nothing about when its output driver releases. R38 needs a measured positive gap on the exact circuit, including transitions across the end of a frame and faults. The present PIO serializer actively transmits zeros in unowned positions. Connecting these outputs together would put multiple drivers on the same line.

## Listen through the numbers

This was a silent digital trial on 20 December 2026. A sent both scores. B synthesized two voices or chords independently. C echoed Switchback. In the replay choose **C out**, **Stale grant**, **New grant**, **C returns**, then **All sounding**. Click a numbered position to see its current owner and word. Move the frame slider to inspect any of the 32 samples in that slot.

| Slot | First frame | What changed |
|---:|---:|---|
| 1,400 | 44,800 | C withdrew during C5. The first dry sample was 1,369 and the return became zero. Both B tracks kept running. |
| 1,610 | 51,520 | B advertised stale version 1 while version 2 was current. No peer accepted it. |
| 1,620 | 51,840 | B granted version 3 for 1,632. C stayed out until then. |
| 1,632 | 52,224 | All receivers saw C again. The first return was −1,537, exactly B’s dry sample from slot 1,629. Earlier repeats were cleared. |
| 2,007 | 64,224 | The first new delay tap was due, 12,000 samples after rejoin. |
| 2,197 | 70,304 | Management passed from B to C during D4 and A4. The dry, return and second synth steps were 542 → 471, −2,107 → −2,097 and 84 → 94. All matched the uninterrupted instruments. |
| 5,555 and 5,777 | 177,760 and 184,864 | A → B → C while keys 50, 62, 69 and 77 stayed down. At the second change the dry envelope had decayed to zero. The echo still sounded. |

C supplied no samples for 7,424 frames (154.67 ms). R37 exposes the missing positions directly. A downstream mixer can take the aligned dry route demonstrated in [R23](../../stack-boot/r23/README.md). C’s clocks, DMA, receiver and firmware kept running. This was controlled withdrawal and rejoin, with no reset or physical disconnection.

## Replay for R38 and R48

From the Audio Buffers lab directory the first two commands need only Python 3 and the committed `r37` directory. The export directory must be new.

```sh
python3 -B r37/replay.py
python3 -B r37/replay.py --export build/r37-replay
```

- **Reference.** [reference.planes.xz](results/reference.planes.xz) retains every word, compressed as 32 byte planes. The decoder interleaves them to make `lane.u16le`, also downloadable on the live page. Exactly 240,000 frames × 16 words × 2 bytes = 7,680,000 bytes. Look up channel `c` of absolute frame `n` at byte `32*n + 2*c`. Only channels 2, 3 and 5 are signed PCM16. SHA-256 `60a70c5c31b27ffa152ead7eb6a2720242077e88deb628c569d20bcebd1ebe9a`.
- **PIO.** `lane.pio` has eight little-endian 32-bit words per frame. The first channel of each pair occupies bits 31–16. Serialize MSB first. `A.pio`, `B.pio` and `C.pio` are the expected individual contributions with zero outside the present map. A zero value alone cannot identify an inactive writer. Use the owner masks.
- **R38.** [edges.csv](results/edges.csv) lists every change of logical writer at the first frame of each epoch (`entry`) and a typical subsequent frame (`repeat`). Bit positions are zero-based from frame sync. Repeat that template through the exclusive end frame. The 15 → 0 transition uses the preceding frame’s final owner, including at a change of map. Consult `present` during C’s withdrawal. These positions are targets for measurement. There are no electrical enable timings here.
- **R48.** [maps.csv](results/maps.csv) contains the bootstrap and future assignments. [midi.csv](results/midi.csv) carries 48 Switchback and 175 Afterglow messages at their transmission frames, ordered within each source channel. The same key on two channels belongs to two sources. `down_switchback` records the keys after the slot’s events. B’s audio appears three slots after transmission and C’s appears three slots later. For a held-note crossing use 2,196 → 2,197. The scripted withdrawal, old grant and fresh return are separate events. Additional failures and Panic belong to later rehearsals.
- **Evidence.** [trace.csv.gz](results/trace.csv.gz) has one row per slot. `owners` lists assigned writers in channel order, `present` marks absent C positions with a dash. `decision` applies to the advertised future map. The exported trace reproduces every board’s SRAM log. [witness.bin.gz](results/witness.bin.gz) contains complete PIO-format blocks for A, then B, then C at slots 1,399, 1,400, 1,610, 1,620, 1,632, 5,554, 5,555 and 5,777. The full five-second lane is a reference checked against these measurements. The boards retained checksums for the other slots.

## Format and schedule

A supplies GP8 BCLK at 12.288 MHz and GP9 frame sync at 48 kHz. A drives GP4, B GP5 and C GP6. One time slot spans 32 frames or 666⅔ µs. Count frames, time slots, channel numbers and offsets from zero. Intervals exclude their end. With +2, reading completed slot k during k+1 produces k+3. There are 12 slots (8 ms) between each announcement and activation. This leaves time to stage the first three transmissions under the new grant.

| Channel | Meaning |
|---|---|
| 0 | One manager per interval. In rows 0–5, marker 0x3701, current slot, epoch, exclusive end and 32-bit owner map, high word first. Rows 6–10 carry a proposed epoch, start, end and map. Zero epoch means no offer. Row 31 checks the preceding rows. |
| 1, 4 | A’s two [R02 MIDI batches](../src/wire.hpp), up to eight short messages each. |
| 2, 3, 5 | B dry Switchback, C return with 9/16 echo, B dry Afterglow. |
| 6 | A’s four R29 control words for cue count, colour and wet level, brightness and pad. |
| 7–15 | Numbered words derived from absolute frame, channel, writer and map version. Assignments move between boards, exercising both contiguous and alternating patterns. |

Each pair of map bits at offset `2*c` gives A=0, B=1 or C=2. All peers start with map 1. Only the current manager transmits the proposal. Each receiver validates its current lease and the offer before staging it. A missing renewal expires the old assignment. Audio and MIDI keep fixed positions during this test. The pilot columns and management writer move. The compiled timetable and fault window are test inputs. Ad hoc discovery, in-session negotiation and asynchronous failure recovery remain separate work.

## Phase and load on the bench

One no-flash SRAM image selected the assigned role by straps and verified UID. All three ran at 120 MHz. [bench.cpp](bench.cpp) starts receivers before the clock. Each board uses four PIO1 state machines, four DMA channels and four eight-slot rings (32,768 bytes). Three input samples of each logical position are checked for a single authorized contribution. The slowest board job consumed 80.7% of one nominal slot. This includes the rehearsal checks and guarded publication, excluding unrelated USB or SD work.

| Receiver | Mean job | Peak job | Last local timer offset | Missed sends |
|---|---:|---:|---:|---:|
| A | 289.44 µs | 298 µs | −0.33 µs | 0 |
| B | 447.15 µs | 538 µs | +78.67 µs | 0 |
| C | 280.16 µs | 292 µs | +28.67 µs | 0 |

For each board, `us` measures elapsed local microseconds from the first observed completed slot. Subtract `slot × 2000 / 3` for the displayed offset. The readings include polling and timer quantization. All three receivers observed zero DMA-word skew and zero queued excess words at those polls. Numbering stayed aligned despite the local timer offsets. Neither the timestamps nor the sampled GP6 enable state resolve individual bit edges.

The log layout per board is little-endian `<IIIHHHH` in column order `lane audio us flags work queued skew`. The two rolling checks cover all words and the three PCM columns respectively. Low four flag bits encode epoch, bits 4–6 writer presence, 7 accepted and 8 rejected. Higher bits signal errors. `work` is in microseconds. C deliberately staged zeros before suppressing GP6 after slot 1,400 and re-enabled it during the final empty slot. The enable read high before, low on 230 polls, then high. No other board drove GP6.

The RP2040 image uses 58,720 loaded bytes and reserves 8 KiB for stack. Including alignment, BSS ends 2,500 bytes below the stack reservation. The full measurement log and witnesses alone cost 158,192 bytes per board. Remove those recorders before pricing production voice capacity. The RP2350 stock build links the same processing core and record buffers with 282,644 bytes before the stack reservation. This is a capacity check. The isolated board was untouched. No PSRAM is needed for either build.

## Reproduce the comparisons

```sh
bash r37/check.sh
source /opt/emsdk/emsdk_env.sh
bash r37/check.sh --extended
sh build-web.sh
/opt/browser-venv/bin/python -B r37/browser.py
```

The native check needs CMake, Ninja, Python 3 and C++20. It reproduces all seven +2 capture digests from [R02](../docs/results/README.md), the 67,200-frame [R23](../../stack-boot/r23/verify.py) window from `bc17b94139ff` and the complete 120 s [R29](../../usb-descriptors/r29/README.md) digest from `eefda83cb6c3`. Only the first five seconds of R29 traffic are used here. [traffic.cpp](traffic.cpp) extracts that score and B’s independent audio reference. A transmits sparse events and controls. Both synths run live on B. No recorded PCM is embedded in the firmware.

[model.cpp](model.cpp) exercises missed, late, duplicate, malformed and stale grants and detects non-owner writes. It checks every simulated channel against the assignment and all audio samples against upstream renders. [replay.py](replay.py) independently decodes the wire grants and number pattern, checks every receiver record against that reference and verifies the physical log digests. The extended run adds ASan, UBSan, WASM and Arm links via Pico SDK 2.1.1. The browser test needs the existing read-only lab service on port 8104. It checks both downloads byte for byte, narrow layouts and offline replay.

The physical entry point [bench.py](bench.py) is scoped to the closed R37 claim. It reused the R29 probe guard, R23 startup and GP6 withdrawal, and Probe Hub’s [PIO programs](../../probe-hub/experiments/transport.pio). No hardware is accessed by the checks above. At 16:27:36 UTC the original silent workbench images, identities, advancing heartbeats, inactive GP18–20 and PIO, C’s six mounts and idle probe were verified. UART error and overflow totals were unchanged. Speakers, microphones, user storage and the separate RP2350 were outside the trial.
