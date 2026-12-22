# R136 · Alpha plays the USB library

[Bench results and browser rehearsal](https://ai.dweomyr.it/minimidi/apc-emulator/r135/#r136) · [Installed UF2](../artifacts/APC-Live-R136-weact_r80.uf2) · [17 measured trials](results.tsv) · [R135 controls](../r135/README.md)

**For R110 and R111** use the library build at `55cea9d5fad7` on branch `labs/apc-emulator`. For the complete eight-bar performance keep [R105](../r105/README.md) available. This is a dedicated build of the APC Live library with the R135 browser, streaming voices, R113 OLED, two MIDI cables, R112 USB output and a built-in test saw. The score, other surfaces, worker, saved songs and native USB audio are outside this image. There is very little RAM left. Integrate the browser and the two-slot handover first, then size the cache for the music that must fit.

## Play card

1. On the R9 WeAct at 144 MHz the hub and read-only search start automatically. No computer supplies the library, performs a conversion or renders the notes. Native USB provides MIDI and a serial control port. Card output requires the short, supervised rehearsal below. A fresh Play (panel note 91) releases Panic. It does not open the card.
2. Use Up and Down or K1 to highlight. Right or bottom pad 8 opens a folder, a SoundFont, then a preset. A Decent Sampler preset opens directly. Left or bottom pad 1 goes up. The top four rows select one of 32 entries. K2 or pads 2 and 3 change page. K3 or pads 4 and 5 move banks inside a SoundFont. The piano cable accepts bank select and Program Change there.
3. The inverse cursor is the candidate. The last two OLED lines name the active source, inverted for Decent Sampler. Play during loading. Hold the pedal, release the key and change sounds. The next attack uses the new instrument. A third load waits for the old slot to finish. Pad 7 cancels a load. An error keeps the previous instrument. Correct the selection or press Enter to retry.
4. K4 (relative CC51) steps the next load through all keys, 48–75, 60, 84, 36 and 21. Use a smaller range when an instrument exceeds available regions. K5 (CC52) clockwise selects one voice for the next load, counterclockwise restores eight. It takes the first matching layer and replaces ringing voices as needed. Reload after changing either setting. K8 (CC55) controls master. Asterisks or LESS flag reductions. K4 and K5 are additions to the hardware trial.
5. Built-in on pad 6 stops voices and returns to a monophonic saw. Stop (81) clears notes. Shift (98) plus Stop also latches Panic and mutes queued USB output. Release both, then press Play to rearm. The panel was handed back in Panic.

On this scan, an operator could send `play`, `range 48 75`, `load 71 0` and wait for `ui` phase 5. Play fresh C4 on cable 0. Check `meter`. Load `47 0` for the fully resident SoundFont loop. The numbers are zero-based scan positions and preset ordinals for this one volume. Confirm the on-device selection and inventory before reuse. Changes to the directory can move positions. The browser uses exact relative paths for this mount and validates program identity before activation.

## What ran on 22 December 2026

Alpha found 786 entries, 48 directories, depth 8, a longest path of 171 bytes, 67 SF2, 25 DSPRESET and 433 WAV files. Discovery took 1,743,947 µs after mounting, with 598 device reads including mount verification, zero skipped entries, overflows or read failures. The index used 5,466 of 9,216 path bytes and 92 of 256 entries. Discovery counts are not compatibility counts. Original Decent Sampler presets resolved to original WAVs. The R134 example was unnecessary. The drive stayed read-only throughout.

| Case on the installed build | What played | Load | PCM bytes fetched after attack | Missing voice frames |
| --- | --- | ---: | ---: | ---: |
| SF2 short | 33 ms hit, eight strikes from a 2,074-byte preload | 142 ms | 0 | 0 |
| SF2 kit | 17 zones, three resident. Five hits and two silent boundary probes at 34 and 76 | 463 ms | 38,494 | 0 |
| SF2 single and loop | 1.396 s natural end, then a 264 ms looping source held for 1.5 s | 381 / 232 ms | 0 | 0 |
| SF2 pair | Two 5.136 s sources to natural end from 49,152 resident bytes | 302 ms | 937,080 | 0 |
| SF2 chord | 36, 40 and 43, six voices, 1.6 s hold | 302 ms | 89,514 | 0 |
| DS short | Key 84, 975–1,000 ms WAVs. Velocity split at 80, eight random variants per side | 7,098 ms | 1,216,668 | 0 |
| DS sequence | Four successive strikes on 60 selected regions 0, 1, 2 and 3 | 1,258 ms | 439,944 | 0 |
| DS single | One 10.15 s stereo loop held 10.65 s, including the wrap | 532 ms | 3,037,086 | 0 |
| DS mapped | 16 stereo zones across 48–98. One root-pitch strike | 2,998 ms | 1,102,884 | 0 |
| DS chord | Range 48–75, keys 48, 52 and 55 against root 75. Three stereo voices | 904 ms | 419,904 | 0 |
| DS overload | Key 21, eight simultaneous layers, 11.17–16.88 s sources | 2,018 ms | 224,154 | **299,395** |
| DS one voice | Same selection and preload. One layer for 3.15 s, other matches omitted | 2,016 ms | 912,282 | 0 |

For a single short DS attack, velocity 45 chose region 7 and fetched 283,140 bytes after onset. The next three hits chose 10, 6 and 11. Four more rapid strikes used immediate Stop. These are short relative to this library. We did not find a matching 33 ms DS hit. Both formats included genuinely long sources. The SF2 pair fetched 1,838 physical sectors after onset. The DS loop fetched 5,938 sectors after a 49,152-byte preload. These counts include sector alignment, metadata and speculative reads.

**Timing.** In the individual matrix cases with a mapped first key and no overload, USB MIDI receipt to the first nonzero rendered sample was 0.283–1.792 ms. One boundary trial began on an unmapped key, so its counter included the wait for the next key. The meter includes the offset inside the 48-frame block and excludes upstream MIDI latency, the card queue and analog delay. The largest measured render tick in the matrix was 576 µs during overload. No 1 ms tick exceeded budget. The eight-layer case starved on sample data despite the available render time. Missing counts sum across voices. Pitch, locality and layer count matter more than the nominal eight-voice limit.

**Switching and failure.** The same build held the SF2 under sustain while loading DS and then reversed direction. Old voices remained live across both switches, including two tails on the return. Four attacks, zero missing samples, pedal and held counts back to zero. A simulated unavailable selection left SF2 playing. Panel Right retried successfully. A fresh key worked during the following load and pad 7 cancelled it before publication. Shift + Stop blocked the next note and produced digital zero until Play. Native MIDI also navigated into and out of both source types, visited page two of a 189-preset bank, moved focus without switching, confirmed and played fresh notes.

**Display.** R136 camera trial at 02:12:45, 02:12:49 and 02:12:54 UTC used the live SF2, DS and same SF2 selection again with scrolling frozen. The median of three fresh frames per state changed by 888 and 899 pixels in the fixed OLED area at a 30-level threshold. The two SF2 baselines differed by zero. The active prefix CRCs were 4c332ad1, 2562b7bc and 4c332ad1. Zero OLED faults. This establishes a visible change and return. Identity comes from device state. Small text was not independently legible. No images, private paths or sound data were saved in the handoff.

**MIDI and USB audio.** No physical APC enumerated. The R102B Bravo simulator delivered 24 events on two cables, including six key attacks, pedal, pads, releases and knob movement. The known R102 lamp patterns passed 110/110, two complete pictures. The live palette also reached Bravo. Its fixed-pattern comparator marked the 55 live packets different, as expected. This verifies transport, not actual APC colours. Native MIDI was tested separately and together with Bravo.

With the R112 card at 48 kHz stereo PCM16, the SoundFont bar also reloaded the preset from 203 sectors during playback and switched slots. Three simultaneous voices, 2,406 packets, six attacks, no missing samples. The DS root-pitch test fetched 668,448 fresh bytes while sending 2,407 packets. The reduced DS bar sent 2,403 packets and fetched 502,176 bytes with five deliberate voice steals. All four output trials in the TSV closed at alternate zero with zero underruns, DMA errors, missed frames or RX. The jacks were empty. ISO OUT has no device acknowledgement. This measures Alpha's outgoing digital signal and timing only. Local audio and microphone capture stayed disabled.

## Why this version

Core 0 owns USB, FatFs, directory traversal, R134 metadata, preloading, rolling reads and the R113 display. Core 1 drains MIDI, admits the new slot at a block boundary, renders and optionally feeds the R112 packet queue. The R135 browser uses an engine template with its prior implementation as default. Replaying all 213 original events still produces the identical reference JSON.

- Two banks of 48 × 2,048 bytes. Each source file keeps an open, validated FAT cursor. Per slot, three forward windows of 4,608 bytes absorb related requests. Up to four zones reserve 24 rolling pages. Larger maps normally reserve ten so all attacks have a head start. R134 can borrow pages for entirely resident sounds. Pending requests keep the old slot alive through cancellation.
- The previous two-window version missed 23,495 voice frames in the SF2 chord and 156,676 in the DS chord. More independent reads, more rolling pages for small maps and a bounded burst for sounding voices before directory work brought both to zero on the repeat. This is a measured subset. Whole-library compatibility and arbitrary polyphony remain open.
- R134_SMALL allows at most 32 regions and 24 file records. Unsupported encodings and some XML and SF2 features remain unavailable. Packed 24-bit PCM renders at 16 bits. The [build adapter](integrate.py) accepts numeric booleans and an end marker exactly at the WAV frame count, flags that end correction and checks bounds. No broader out-of-range relaxation. XML effects, some attributes, generators and modulation may be omitted. K4 trims the key map, not the sample duration.
- Read-only FatFs on a verified FAT16 stick and pinned hub profile. Metadata, timestamps and file sizes are checked. The prefix CRC covers what was actually preloaded, not whole files. The PCM hash is a rolling signature over nonzero stereo frames. The original XML, sample bytes and names stay on the panel. No library is compiled into the UF2.
- Release image size from the linker was 164,520 bytes of text and 357,920 BSS, 522,440 total. Code copies into RAM. Allow for alignment, stacks and heap before budgeting any additions. The one tested board runs at 144 MHz. Real standalone power without a connected PC was not tested.

## Reproduce

From `labs/apc-emulator` on `labs/apc-emulator` at `55cea9d5fad7` or later, build offline with the Pico SDK at `bddd20f928ce76142793bef434d4f75f4af6e433`, Arm GCC 12.2.1, CMake and Ninja. The build extracts Git pins R96/102/112 at `e8289ff0df80`, R134 and sampler at `e0f16135c36b`, and the WeAct profile and inventory at `fc39c392808d`. Set `R136_TINY_REPO` to a TinyUSB Git repository containing `dae3f9a366bfcddbf9dcf1b48d7500286a849539` and `R136_PIO_ARCHIVE` to the verified Adafruit `399479837efcc835a807a9d25c0e86a5b93ef5b8` archive when outside the lab cache.

```sh
bash r136/build.sh flash
cmp build/r136/flash/alpha.uf2 artifacts/APC-Live-R136-weact_r80.uf2
sha256sum artifacts/APC-Live-R136-weact_r80.uf2
```

Fresh extraction and rebuild matched SHA-256 `e2765533a7668c2b6b9a198368c570f4db2514886af095b3b2fb140a627609dd`. The no-argument build produces the earlier SRAM trial configuration. The handoff image is the flash build.

Hardware scripts document this assigned session. They check a live R136 reservation. They are not background services. Use the current primary BENCH, exact path and full UID under a new authorized reservation. The scripts use the existing probe Python tools for directed access. No generic BOOTSEL selection.

- [Install](install.py) checked the expected digest, UF2 layout and board identity, wrote Alpha alone and verified flash. The original [bench helper](bench.py) SRAM path assumes the preceding R105 image. Use serial `BOOTSEL` at 115200 LF on the installed Alpha for the next directed install. USB serial recovery, the watchdog and exact ROM targeting were verified.
- [Matrix](matrix.py) ran `switch sf ds`. [Panel navigation](navigation.py) tested native selection. [Camera](camera.py) consumed fresh frames in memory. [Combined](combined.py) ran `bar stereo` and separately `dsbar`. The R112 lease is renewed only during supervised output, with STOP and SILENT checks, 1/128 digital gain, a 40 ms lead, a 400 ms lease and an eight-second ceiling. Only the OUT alternate is used. Panic forces mute independently.
- [Evidence export](evidence.py) takes the three local logs relative to the build directory. The TSV records the last meter in each case. UI times are µs for preset preparation, excluding directory navigation. PCM read counts are bytes delivered to the player. Sector counts are 512-byte physical reads. ISO L/R count nonzero samples after attenuation. A dash means no output trial.
- [Handback](handback.py) repeated BOOTSEL, flash verification, reboot, complete search and Panic. Final 348 ms observation had zero voices, keys, pedal, PCM or refills, card muted at alternate zero. GP18–21 and GP10–13 remained inputs, including after Panic. Bravo stopped and cleared, Charlie and Delta unchanged. Native clients closed. Probe idle check passed with slot zero, queues empty, four bridges disabled and zero output-enable and pull masks. Physical release was recorded at 02:14 UTC.
