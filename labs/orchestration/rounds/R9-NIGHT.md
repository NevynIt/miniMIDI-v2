# R9 concert · 21–22 December 2026

**Deliver by 08:00 Europe/Rome on 22 December.** One playable [APC Live](../../apc-emulator/performance/) on the wired panel. Alpha runs the show, with or without external storage and Delta. Bravo, a USB sound card and the replacement USB stick share the black hub. Alpha’s SD card has been removed. Keep SD and local I²S disabled on Alpha. Check for the APC each time. The simulator covers missing hands, with separate evidence for real USB and physical keys. [Bench](../../environment/BENCH.md) · [camera](../../environment/WEBCAM.md#verify-a-visible-output) · [queue](README.md) · [briefs](PLAN.md)

## Tonight's running order

Start with the individual hardware checks. Three other labs can work offline at the same time. The numbers identify the briefs. The table shows how their results come together. The software jobs can start as soon as their own inputs are ready.

| Round | Owner | Where | Question to answer |
| --- | --- | --- | --- |
| R95 | Probe Hub | Panel | Which individual peripherals respond, starting with the speaker? |
| R96 | USB Descriptors | Offline | Can the controller, guest and PC each come and go without stale notes? |
| R97 | Audio Buffers | Offline | Does Panic mute even with both audio buffers full and DMA stalled? |
| R98 | mMedia | Offline | Do eight original drum sounds, Reed and Halo fit a 64 KiB bank? |
| R99 | DSP-VM | Offline | Can a sampled attack, synth body and effects share the same voice? |
| R100 | Patchbay | Offline | Can we unplug the keyboard during a chord while the backing band continues? |
| R101 | APC Emulator | Offline | Does the complete APC Live player fit Alpha and work without storage? |
| R102 | USB Descriptors | Panel | Can Bravo replay both controller cables through the hub and receive the lamps? |
| R103 | Object Store | Panel | Can Alpha load a sound from external storage? Check the USB replacement separately from the failed SD attempts. |
| R112 | USB Descriptors | Panel after R102 | How much storage traffic can the hub sustain alongside MIDI, lamps and duplex audio? |
| R104 | Stack Boot | Panel | Does Delta compute different musical answers and recover mid-phrase? |
| R105 | APC Emulator | Panel | Can we leave a playable first version on the speaker before trying extras? |
| R106 | Sequencer | Offline | Can we capture, loop, break and return to the same beat in eight bars? |
| R107 | Lua Runtime | Offline | Can a second arrangement play straight from the firmware? |
| R108 | Virtual Rig | Offline | Do the simulated and native performances agree down to note ownership and sound? |
| R113 | Probe Hub | Offline | Can the OLED report scene, sample source, level, Delta and Panic? |
| R109 | Audio Buffers | Panel, time permitting | Are the three wired TDM lanes reliable while the control bus is busy? |
| R110 | APC Emulator | Panel | Which combination works together on the travel build? Install that one. |
| R111 | Probe Hub | Panel | Can a second operator reproduce the show on the unchanged installation? |

## Additional experiments

The full programme has 47 briefs, including three for the separate PiZero and a comparison with Alpha. The trial order depends on working connections and completed builds. The aim is to leave one usable player, with further modes only where they pass. Independent teams prepare code, cross-builds and reference traces while a single operator has the panel.

| Round | Owner | Where | Question to answer |
| --- | --- | --- | --- |
| R114 | Object Store | Offline | Can one mass-storage interface expose two read-only volumes and survive eject and reset? |
| R115 | mMedia | Offline | Can we open the real sample editor and APC simulator from local files, with no network? |
| R116 | Virtual Rig | Offline | Can a browser play locally, follow Alpha or edit an effect without changing the physical keyboard's focus? |
| R117 | Patchbay | Offline | Can every affected worker agree on a reroute before it takes effect? |
| R118 | Lua Runtime | Offline | Can the browser upload a phrase, lose the reply and learn whether it took effect? |
| R119 | DSP-VM | Offline | Can Bravo add an octave while Charlie supplies only the echo? |
| R120 | Audio Buffers | Offline | Can the three fixed lanes carry the rack and stereo bridge signals? |
| R121 | Object Store | Panel | Can the PC open both read-only volumes and copy the studio pages during MIDI playback? |
| R122 | USB Descriptors | Panel | Can the Alpha and Charlie USB clients exchange stereo and MIDI through the boards? |
| R123 | Stack Boot | Panel | Can a browser on Alpha move the music among four real boards? |
| R124 | Virtual Rig | Panel | Can the browser join mid-song, switch sound sources and leave without cutting the band? |
| R125 | Sequencer | Offline | Does an answer preserve the player's hesitation as well as the quantized score? |
| R126 | Stack Boot | Offline | Can Delta answer a gap it hears in the digital signal? |
| R127 | USB Descriptors | Offline | How much clock drift can the stereo bridge absorb? |
| R128 | DSP-VM | Offline | Can a drum change a held chord's timbre without another key attack? |
| R129 | Lua Runtime | Offline | Can we teach the band a two-bar knob gesture, then take it over live? |
| R130 | Patchbay | Offline | Can we play only the reflections of the chord by subtracting synchronized stems? |
| R131 | Probe Hub | Panel, conditional | After an agreed intervention, which missing physical paths now pass? |
| R132 | DSP-VM | Offline | Can a chord keep sounding while a new native instrument loads from a much larger catalogue? |
| R133 | DSP-VM | Panel after R132 | Can Alpha fetch, link and play a new program mid-song, then evict it and return to it later? |
| R134 | mMedia | Offline | Can Alpha open a real SF2 preset and a Decent Sampler preset with its WAVs in bounded RAM? |
| R135 | APC Emulator | Offline | Can the player browse folders and presets on the OLED while the keyboard still plays? |
| R136 | APC Emulator | Panel | Can both formats play live from the same USB stick, from a short drum hit to a layered sustain? |
| R137 | Stack Boot | PiZero | Can the board reflash over USB and read a sample from the card while Jill is here? |
| R138 | Object Store | PiZero | Can the same file API browse, stream, save and reopen on SD? |
| R139 | mMedia | PiZero | Can the PiZero prepare an instrument on microSD and play more voices from it? |
| R140 | Object Store | Panel after R138 and R142 | Can Alpha prepare the same instrument on its USB stick, and how do file operations and polyphony compare? |
| R141 | Sequencer | Offline, spare time | Can I loop the music, unload its instruments and overdub a new band on the same voices? |
| R142 | mMedia | Offline | Can miniMIDI and mMedia prepare the same playable octaves, and how much firmware space does it take? |

### Standalone RP2040-PiZero

This branch is independent of the travel panel. Jill completed the first install of Probe Hub Bench Link 1.0, generic RP2040, SHA-256 `59f4a7647db1e6be71381d5389942ed470c0bfed523a7ff9fbbdc2a29af65158`. The bootstrap provides USB serial and UART0 on GP0/1, leaves SD alone and enters the ROM on a watchdog timeout. A serial `id` followed by LF returns the full flash UID. Use `bootsel` with LF to enter the ROM. A normal `reboot` starts the application.

R137, R138 and R139 each require the exclusive `pizero` reservation. Jill confirmed the Waveshare board, native USB connection and preloaded card. Bind only the new physical USB port and check the full UID against the current R9 inventory. Verify that same board before and after each change. Target the exact port through each ROM transition. A generic BOOTSEL name alone cannot identify it. If tools cannot target it individually, pause that trial. Keep all access separate from R9, its probe, hub and storage. Use digital audio and keep SD read-only except for the R138 save and the separate R139 prepared bank below. Keep recovery working and return the port closed. Jill authorized a fifth independent owner exclusively for this board. The night cutoffs apply.

For the Waveshare board use its [schematic](https://files.waveshare.com/wiki/RP2040-PiZero/RP2040-PiZero-Schematic.pdf), SPI0 SCK GP18, MOSI GP19, MISO GP20 and CS GP21. Set the last two explicitly since the installed SDK profile defaults to GP16 and GP17. These pins apply only to this PiZero. Alpha’s GP18–21 stay released.

### One file API for SD and USB

Select the volume once. The same browser, sampler and explicit save operation should then work with either medium. Object Store runs R138 on the PiZero and R140 on the panel in separate claims. Both tests share a pinned client and workload. Use the existing FatFs paths, the published R134 `IO` and folder walker (tested pin `8894d7718588`) and R65 save work where useful. Keep transport details in the driver. Identify unsupported capabilities and handle media changes explicitly. A stale handle must never read from a different volume.

* **Compare behavior.** With the same application calls list and page a directory, stat, open, seek, read unaligned and at EOF, stream, close, create a new save, sync, close and reopen. Check paths, lengths, checksums and failures. Rehearse missing media, short reads, duplicate names, full media, cancellation, stale handles and interrupted saves on disposable images. Keep failures and simulations distinct from hardware results. Prove that the client produces identical bytes and a matching digital phrase from identical input.
* **Test saves on the real media.** For this file API comparison Object Store may add a new, uniquely named test folder on PiZero SD in R138 and on the R103 stick in R140. The prepared sample folders are separate. Jill sets no size cap. Size the common test data to show sustained performance within the available space and leave room for the instrument library. Write the fixture once per medium, reuse it for read trials and measure explicit saves without wear loops, drive fills or destructive stress. Verify identity, existing data reads, filesystem health and free space first. Use one exclusive writer, with playback stopped and host export closed. Create new files only inside that folder. Preserve every pre-existing file. Use the same deterministic original sample and small preset on both drives, allowing for allocation overhead. Sync, close, remount read-only and verify all bytes. Report actual flush support and leave the test folder in place. If creation is unsafe or fails, stop writing, document it and continue independent read checks. No formatting, repair, deletion or overwrites.
* **Time the same work.** Measure on the board, excluding log and serial transport. Separate discovery, mount, directory walk, open, first byte, cold and warm sequential reads, seeded random seeks, interleaved cursors and save, sync, close and verification. Use identical offsets, sizes, seed and cache budget. Include 512 B and 2 KiB reads and a larger sequential burst. Compare idle and matched MIDI or digital render load separately from the heavily loaded USB hub. Record repetitions, delivered bytes per second, median, p95 and worst latency, errors, RAM, longest service gap and missed audio deadlines. Record clock rates, negotiated links, filesystem and cluster size. Label measured streams and trace-based estimates separately.
* **Explain the musical result.** At 48 kHz stereo packed 24-bit, one sustained stream needs 288,000 bytes/s. A 2 KiB refill buys 7.11 ms. Show whether each path can sustain that rate, the prefetch needed to cover stalls and when full preload is necessary. Separate the cost of the API from the driver where possible. Compare complete PiZero SPI/FAT32 and Alpha PIO-USB hub/FAT16 paths. These boards, drivers and filesystems differ. Keep raw library names, file contents and identifiers private. Show the common code, comparison table and gaps on the lab page.

### Live audio overdubs

R141 is an optional offline trial. Start a drums and bass performance and close the loop on a bar boundary. Play the recorded stereo frames alone after unloading the instruments. Use that space for a new instrument and record its live part over the loop. Repeat with a third sound. Compare layers against a reference sum. Check that the old loop enters the mix exactly once per pass at unity, test intentional feedback separately and let the player undo a pass. Show the voices, RAM and processor time reclaimed, including the cost of streaming the loop.

Run the same take on one simulated storage board, then alternate the previous and next takes across boards on one transport. Model the link and bounded buffers, clock drift, late blocks and a stalled write. Measure wrap timing and discontinuities, clipping, missed deadlines and recovery to the last complete pass. Use R15 and R120 now, adding finished R138 or R140 traces if available. Identify simulated writes and board limits clearly. Use only internal digital sources and simulated media. No hardware allocation or physical recording. This experiment never delays the travel build.

### Play the USB library

Jill put almost 2 GB of samples on the stick for live use. R103 verified sample reads from three SoundFonts. That initial scan stopped after three matches. Search the library progressively, including nested folders and long filenames. Offer usable entries early, then keep discovering. Keep the original media read-only during playback. Use an existing validated index if available, or create a bounded working index in memory. Keep the library, actual filenames, captures and private display frames out of Git and public pages.

R134 and R135 work independently from finished inputs. Use R12’s sampler and index, R14’s cache and R76’s handover as references. Match by stable relative source and preset identity. The browser requests a folder page, preset and generation. The loader reports progress, playable regions or a specific error for that request. A late reply cannot replace a newer choice. Display source format, local name, bank or preset, loading state and the actual sounding choice. Preserve old voices until released. Load outside rendering and service the USB host while waiting. Show unsupported features and any reduction in layers or sample length.

R136 runs this matrix **separately for SoundFont 2 and Decent Sampler**, using several of Jill’s instruments where available. Select by the actual zones and duration of the samples. A large file alone establishes neither complexity nor duration.

| Sample choice | Simple instrument | Complex instrument |
| --- | --- | --- |
| Short | A single percussive sound, rapid repeated strikes and instant stops | A mapped kit or layered attack, soft and hard hits, key boundaries and successive variations |
| Long | A single sustained sound with a natural tail, held beyond the resident buffer | A layered or stereo instrument, chords, transposition, loop boundaries, sustain pedal and overlapping releases while switching presets |

For each format show a real selection on the OLED, send fresh MIDI notes after loading, verify source reads, region choices and distinct digital audio on Alpha. Compare real APC input if present, Bravo replay and native MIDI separately. Switch SF2 to Decent Sampler and back under sustain. Prove a true long read by measuring new USB bytes after note-on beyond the initial cache. Report full preload, loop reuse, partial playback and continuing disk reads separately. Measure discovery and load times, key-to-first-sample delay, RAM, polyphony, misses and recovery from a simulated unavailable file. Keep a playable subset if streaming saturates. Repeat with MIDI, lamps and available USB audio together. Capture the simplest working route in R110 and confirm it with R111.

Use Jill’s originals first. If a full search finds no complete Decent Sampler preset with its WAVs, Jill permits the R136 operator to add one separate folder with the R134 original example. Verify drive identity, volume and space after handback. Choose an unused directory, preserve existing files, use one writer, sync, close, reread and return to read-only access. Label it as a lab example. A scan timeout, unsupported preset or missing reader is not evidence that the files are absent. A packed bank or standalone WAV does not establish a live Decent Sampler result.

### Prepare higher octaves

R142 asks how much extra space on SD or USB will let a player hold higher notes without gaps. Use the finished R134 reader at `e0f16135c36b`. Develop the firmware converter and mMedia option offline. Pin one portable implementation, test bank and score for the two hardware runs below. Keep the travel build independent.

* **Prepare a copy.** Let the musician pick local instruments in mMedia, preview the space needed, choose a budget and export to a separate download. Process samples in bounded batches, reuse identical regions and keep originals intact. Exercise PCM16 SoundFont 2 and loose Decent Sampler presets with PCM16 and PCM24 WAVs. Prefer ordinary SF2 and preset/WAV outputs that reopen through R134. Flag unsupported mappings. Keep user files private.
* **Compare pitches.** Start with the original and add filtered copies rooted one and two octaves higher. For normal pitch tracking, the octave-up copy has half as many frames at the same sample rate and plays at its new root. Preserve the intended tuning, duration at each key, velocity layers, stereo pairing, transients, loop boundaries and releases. Keep a voice on its selected sample through sustain. Check keys on both sides of each split, pitch bends and aliasing against a high-quality reference. Try closer spacing where a level still overruns the drive or loses too much treble.
* **Separate the costs.** Compare unprepared and prepared at identical resolution first. A 22,050 Hz mono PCM16 source needs 44,100 bytes/s at its root and 88,200 one octave up. At 34 ms per 2 KiB the ideal ceiling is about 60,235 bytes/s. Stereo 48 kHz PCM24 needs 288,000 bytes/s even at its root. Compare a separate lower-rate or PCM16 option and an explicit mono mix if useful. Show the musician which trade-off is necessary, including when only preloading works.
* **Prove it in the player.** A/B the same notes, long tails and chords in native and browser playback with R134’s compact cache. Repeat Dusk C4, C5 and C6, the 34 and 68 ms read profiles and an isolated 130 ms stall. Count new reads well beyond the preload, gaps, startup delay, RAM, polyphony and extra disk bytes. Reuse completed SD and USB traces where available. Label simulations. Make the opt-in listening comparison reachable from R134 and offer a recommended setting per storage budget.

### Prepare on miniMIDI

Give the musician a deliberate **Prepare** action for a selected instrument. Show the estimated space and chosen pitch range before writing, then progress and the resulting playable preset. A local command is sufficient for the first build. A computer may issue the command, but the microcontroller must read, filter, map and save the samples itself. Keep mMedia available for editing and reference checks. Never start conversion on boot, browse or note-on.

R142 supplies a portable C++ implementation and test vectors. Stream bounded blocks, retaining filter history across reads and flushing the final partial block. Preserve stereo and loop alignment. Test several block sizes against the same reference, including boundaries inside a packed PCM24 frame. Account for rounding differences and verify the mapped keys with R134. Use internal RAM and service USB, cancellation and the watchdog between blocks. Store the bank on the selected medium. Keep sample data out of firmware flash.

Measure two otherwise identical linked builds per target with preparation off and on. Report additional flash bytes including code, tables and initialized data, static RAM, peak stack and working buffers. Separate any filesystem writer cost already paid by the player. Distinguish an isolated converter build from the actual player. On each board report elapsed time through sync, verification time, bytes read and written, peak RAM and progress during the longest stall. Supply the exact operation to repeat it.

### Prepared samples on both boards

After R142, mMedia runs R139 on the standalone PiZero microSD and Object Store runs R140 on Alpha’s black-hub USB stick. These are two real-time hardware measurements. Either can go first. Both can run at once with their own claims and targeted device access. Keep the existing player and file service checks. R110 does not depend on this comparison.

**One bank and score.** Pin the R142 generator, source revision, file lengths, checksums, key map and timestamped MIDI performance. Use the same long stereo PCM24 source on both boards, such as R138 Tide, plus a musical sample that fits the slow path. Compare the original with a straight PCM16 copy at the same rate and channel count, then PCM16 with filtered higher octaves. The R12 player already skips the lowest byte on PCM24 decode. A straight conversion can therefore be checked against the exact decoded reference. At 48 kHz stereo the root costs 288,000 B/s in PCM24 or 192,000 B/s in PCM16 before caching. Try denser pitch coverage up to roughly three times the original storage where useful. Jill is comfortable with that expansion. Measure the actual size. Show lower rates, mono and preloaded attacks or loops as separate options. Try a representative sample from Jill’s own library where accessible, keeping it private and distinguishing it from the matched bank.

**Run Prepare on each board.** R139 converts from card to card on PiZero. R140 converts from stick to stick on Alpha. Use the same R142 code and the R138 file interface. Start with the verified Tide source already on each drive after its save test. Exercise a selected library instrument where supported. Reopen the generated preset and compare its files, metadata and rendered phrase to the pinned reference. Run the voice test from the board’s own output. If only a computer-prepared bank works, record that playback separately and identify the failed preparation step.

**Write once, play read-only.** Only the assigned operator may create the prepared test set in a fresh, uniquely named folder on the assigned drive. Reuse verified existing inputs in place. Keep the R138/R140 parity fixture and its write protections intact. Check the drive, free space and filesystem first. Stop playback and close exports. Use a separate create-new path restricted to the new folder and declared outputs. Publish the preset last, reuse a verified match on repeat and ignore incomplete sets. Test cancellation, short writes and interrupted preparation on disposable images. Sync, close, remount read-only and verify each file against the manifest before playing. Leave originals and prior test folders intact. On a write fault stop writes and record the precise failure. Use the USB recovery guidance below on Alpha. No hardware access for R142.

**Count the notes that actually sound.** Run each board’s own sampler at real-time 48 kHz with the same cache and voice settings first. Play high notes and crossing splits, simultaneous chords, staggered attacks, sustain, overlapping releases and a final Panic. Increase the load from one note, bracket the first repeatable failure and test every intervening count near the boundary. Verify all voices contribute and remain in time against the matching offline render. Exercise independent file positions beyond the cache for multiple refills. Report notes, layers, active voices and distinct streams separately. Repeat shared-sample chords and fully resident loops separately to expose cache reuse. Record the stock and tuned voice limits, buffer sizes and pinned versus rolling pages. R138’s PiZero storage test passed three times with 16 KiB through a 33 ms stall and failed twice at 4 KiB. Check the effect of buffering on actual notes. If the software ceiling is reached cleanly, report a lower bound and identify the ceiling.

**Report sustainable polyphony.** Repeat the last clean and first failing cases at least three times. Count steals, dropped or silent notes, lost releases, starvation, late 1 ms blocks and clipping. Show actual bytes read after note-on, refill p95 and worst delay, CPU and peak RAM, preload time and the first limiting resource. Count only complete runs at real-time pace with all intended notes and no faults. Distinguish streamed polyphony from preloads, offline renders and estimates. On Alpha repeat the winning case with the verified R112 USB settings and MIDI and lamp traffic. Give R110 a conservative playable setting. Each owner publishes its measured rows using the same units. The second finisher compares both sets if available.

### One hub under load

R103 found a USB stick on port 1, the sound card on port 2 and Bravo on port 3. Recheck the live tree. R102 establishes the real two-cable performance and lamp return with the other devices attached and idle. R112 measures the same eight bars with each workload alone, then pairs and all three. Try a held chord, a fast drum roll and a full lamp repaint while the next bank loads. Test stereo output, mono input and both together, with digital markers and the jacks empty.

Use only repeatable reads of verified test material from the identified drive. Sweep sequential and scattered bursts from one sector through 4, 16 and 32 KiB where they fit. Increase event and lamp rates separately. Log completed reads and matching bytes, p95 and worst note delay, lost releases, lamp lag, missed audio deadlines, drift, endpoint use and CPU and DMA margins. Repeat the last clean step and the first failing step, or report the highest load tried. Back off storage first. Verify Panic, recovery and another clean run without replugging. Give R110 a sustainable setting with headroom, including a preload-only option. A successful mount proves discovery alone.

#### Which USB limit did we reach?

R112 should distinguish setup, sample reads and sound-card playback. Keep the existing driver as a reference and change one variable at a time.

* **Setup.** [TinyUSB 0.21.0](https://github.com/hathach/tinyusb/blob/dae3f9a366bfcddbf9dcf1b48d7500286a849539/src/host/usbh.c#L192-L222) queues control requests and executes one at a time. Data endpoints can still make progress together. For a discovery or restart failure, [TinyUSB 0c7b611b](https://github.com/hathach/tinyusb/blob/0c7b611b78cecaf8a5aeb61d898b93847a62157b/src/host/hub.c#L331-L332) includes the VIA descriptor correction used locally and [PIO host restart support](https://github.com/hathach/tinyusb/pull/4586).
* **Sample reads.** [Pico-PIO-USB 0.7.3](https://github.com/sekigon-gonnoc/Pico-PIO-USB/blob/b186e36bea0f3bcc2ee94ca1fa81e7f71281443a/src/pio_usb_host.c#L296-L346) visits each ready endpoint once per millisecond. A 2 KiB read needs 32 packets on the stick’s 64-byte endpoint. R103 measured about 34 ms including overhead. Compare [Adafruit 39947983](https://github.com/adafruit/Pico-PIO-USB/blob/399479837efcc835a807a9d25c0e86a5b93ef5b8/src/pio_usb_host.c#L641-L665) with ordinary bulk IN bursts off and on. Build both with `PIO_USB_HOST_BULK_STREAM=1` for the shared constants, leave the ring unattached and toggle `PIO_USB_HOST_BULK_IN_BURST`. Use the same multi-packet requests. Check matching bytes, p95 and worst refill time, MIDI releases and 1 ms audio deadlines together. Report any local changes separately. R136 and R140 can reuse a verified setting. R110 should keep preload available.
* **Audio direction.** [Upstream 619cbf2d](https://github.com/sekigon-gonnoc/Pico-PIO-USB/pull/219) adds guards for isochronous input and refuses isochronous output when enabled. A working microphone endpoint gives no evidence of speaker support. Test output only with a driver that supports the packet sizes and transfer type.
* **Saves.** Bursts above apply to reads. For authorized USB saves in R133, R136 or R140, check [TinyUSB’s failed-command fix](https://github.com/hathach/tinyusb/pull/4009) or equivalent handling in the selected writer. On an uncertain write, stop issuing commands until transport recovery and drive re-identification. Check status and byte counts and verify the data on reopening. Rehearse failure on disposable images only.

### Browse more instruments than fit in RAM

R132 and R133 use the same test. Hold the first instrument, request a second and keep playing. The first notes should ring out on the original code while new attacks use the replacement. Select more instruments than the pool can keep, then return to the first one. Measure the cold read, dependency resolution, linking, switch and first note. Compare with a cache hit. Show library size, executable bytes, simultaneous voices and audio deadlines separately. If a request fails, retain the previous sound and let the player retry.

Use R17, R35 and R36 for the Arm loader and memory budget, R90 and R91 for stored objects, R18 for note continuity and R99 for the concert comparison. Build trusted test modules locally. Verify them against a manifest pinned in the test build. Keep user-supplied code and automatic execution out of the test. R133 tests the actual USB store first. Jill authorizes its assigned operator to add one separate folder of locally built test instruments on the verified R103 stick. Use a new directory such as `miniMIDI/NATIVE01`, choosing another unused number if occupied. Check the latest handback, match the drive and volume, confirm free space, use a single writer and preserve all existing files including NIGHT8. Sync, close and reread the pack against the independent manifest before loading any instrument. Run the performance with read-only access. If USB cannot be verified or sustained, test a read-only flash store and state which result is missing. R110 can omit the experiment and still ship the proven player.

**One cable and two volumes.** The whole-card permission applies only to SD on the trusted computer. With SD removed, use the flash launcher and a labelled synthetic image or a curated demo image from the verified USB store. Keep unrelated drive contents private. The flash side exposes selected files only. Unmount and disable all writers before exposing SD. Keep other card data local and private. Test two actual volumes separately from a synthetic second drive. Never infer a successful SD path from a page served by flash. Open the delivered mMedia and APC files in a browser with the network disabled. Compare one phrase rendered in the browser with the same phrase rendered by Alpha.

**Real placement.** Alpha keeps Reed, drums and the dry mix. Bravo returns a second voice. Charlie processes an echo. Delta composes replies. Change their assignments from the computer through Alpha, then close the browser. Solo each contribution, withdraw a worker and demonstrate which part disappears. The editor should show accepted changes and give a reason for rejected ones. A stale browser edit or a single missing acknowledgement must not cause a half-applied change.

**Bridge proof.** Tonight Jill chose two native USB links on one lab computer. Two isolated clients, one per device, must exchange notes and different left and right patterns through the panel. Test a straight pair, crossed channels, isolated outputs, a mix and a simultaneous answer. No host software bridge. Real independent computers and their clock domains remain a separate future test.

**Admit by evidence.** The wired panel is the scarce resource. Keep the R105 player and R104 worker available while testing USB. After R102 and R112, prioritize the ready USB player and native loading trials. Give R136 first choice if both are ready. After R138 and R142, run R139 independently on the PiZero. Prioritize R140 on Alpha after the live player and native loading trials and before R121. Start R133 and R136 before 04:15 Rome. R109 precedes R122 and R123. R121, R122 and R123 are the highest-value extended checks. Fold R124 into a short additional pass where possible. Do not spend the whole window trying to mount an absent card or attach an unresponsive USB hub. A failed clock, card or hub still allows independent trials. Record any simulated replacement and retain the strongest installed result.

**Time reserve, Rome.** Stop adding low-priority physical trials by 04:15. Start no new preliminary panel trials after 04:45. Hand the panel back by 05:30. Give R110 priority as soon as the useful inputs are in, and by 05:35 at the latest if available. Aim for independent checks by 06:30 and release by 07:45. The schedule ends at 08:00. Protect at least 5% of the weekly allowance for wrap-up. Switch to the release early if 14% or less remains.

## Ideas from the twelve labs

The experiments share one piece of music so that each team can hear and measure what another team changed. The middle two bars are the invitation to improvise. These are proposals and acceptance tests. The handback records which ones ran on the installed player.

| Lab | What to try | Where to look |
| --- | --- | --- |
| APC Emulator | Hold a chord, let Delta answer, then capture just its answer into a spare clip. Mute Delta, edit a note and play the answer yourself. | R101, R105, R125 |
| mMedia | Play an eight-piece kit and a Reed with a sampled attack even on a bare board. Open the editor and simulator from the card. Let Charlie restore just the tail of a drum sample missing from the flash version. | R98, R115, R119, R121 |
| DSP-VM | Hold a key while the drummer changes its tone. Take the sample, synthesis and effects apart to hear what each contributes. | R99, R119, R128 |
| Sequencer | Delay F4 ever so slightly. Trade the exact performance with its quantized twin during the break. | R106, R125 |
| Lua Runtime | Teach the band a two-bar knob move, let go, then reclaim the knob without a jump. Let Afterglow keep playing after the browser leaves. | R107, R118, R129 |
| Stack Boot | Ask Delta to fill the quietest gaps. Mute a hit without changing the note list and see if its answer moves. Reboot Delta and keep playing. | R104, R123, R126 |
| Patchbay | Move the echo during a held chord. Subtract the dry sound to hear only the reflections. Remove one keyboard without silencing the rest. | R100, R117, R130 |
| Audio Buffers | Stress the inter-board lanes and Panic. Have Charlie reverse one quarter-second of a played hit so it leads into the returning downbeat. | R97, R120, R109, R119 |
| USB Descriptors | Reconnect a two-cable controller and restore every lamp. Exchange stereo through the panel. Send one beat as audio and as MIDI, then hear how far apart the two arrive. | R96, R102, R122, R127 |
| Virtual Rig | Join the band mid-song. Give a listener on Charlie a secret stereo answer that disappears in the mono mix, then bring it into the room at the break. | R108, R116, R124, R130 |
| Object Store | Identify a real SD performance by its unique Halo, open two drives, then take the concert home as an editable score that survives losing the card. | R103, R114, R121, R125 |
| Probe Hub | Check every device and show readiness on the OLED. Let Bravo secretly skip a beat and see whether Delta finds it in Charlie’s echo. Verify the final player unchanged. | R95, R113, R126, R131, R111 |

## What to play

Start from silence. Press Play, try four kick strengths and hold a Reed chord over the drums. Bring up the tone and send, call a new scene, listen for Delta's answering part, then mute just that part. Record D4–F4–A4–C5, take your hands away and let the loop play. Drop bass and drums for two bars and bring them back. Finish with Shift + Stop. A page change, Record or an old queued key must leave Panic in force until a fresh Play. The installed player card should give exact gestures for the controls that passed.

The bench can demonstrate three different things. A software replay exercises musical behavior. Bravo acting as a two-cable MIDI device also exercises the physical host, hub and return messages. Only the real APC proves its own keys, pads, pedal and lamps. Report each independently. Likewise, distinguish playback without any PC services from booting on independent power with the PC physically absent. Save a deliberate play command for a local control if available, without losing the independent Panic function.

## Evidence to bring back

- For R95, report the actual peripheral, stimulus and response, including distinct mic slots, timed output then silence, visible OLED change, one dim LED, SD reread and each USB interface. An unpopulated connector is absent. An untouched wire is unverified.
- For the performance, record model, build, bank and score, worst render block against 1 ms, SRAM headroom, queue losses, DMA starvation, peaks and clipping, gated notes and post-Panic silence. Attribute any reduction. Compare Halo from the verified external source and Delta’s fresh answers with their fallbacks. Preserve anonymous event timing and reference checksums for tomorrow's bare RP2350 and RP2040.
- Run a restart with no PC commands or clock. Check local play when storage fails or the worker vanishes, and that recovery still works. Record which build remained installed, how to play it, the last verified release, and any unperformed cold-power or physical-controller test.

## Physical checks before combining features

Read the latest handback every time. R95 initially saw an unexpected high on GP19, no CMD0 response from the SD card and no hub attachment. For any unresolved branch keep its drivers disabled even on reset, especially GP18–21. Alpha must be able to boot with local I²S disabled. On that path render privately and use the native USB and browser alternatives. Check R95 or R131 for any subsequent clearance. A software pass cannot clear these hardware findings.

**USB sound card priority after R131.** Keep GP18–21 released, including reset, and Mic 1 disconnected. The black hub identified Bravo and a card advertising 48 kHz, 16-bit stereo output and mono input. Streaming remains untested. After R103 releases the USB stick and R102 completes, prioritize R112 before other expansion work. Start R112 before 04:15 Rome. Test each direction separately so an input failure cannot mask usable playback. Leave the card optional at startup. R110 should use the verified mode if it fits. R111 should check it on the installed build, with the PC out of the audio path.

The audio jacks are empty. Test the USB streams as wired. Use separate left and right markers in the digital output, and count mono input packets without interpreting silence as a dead microphone. An analog loopback is outside this pass. Use controlled, bounded levels on a confirmed output path only. Respect SILENT for playback and input. Never route live input back to the output. Report actual USB transfers, verified signal and audible results separately. An empty jack permits USB transport checks but cannot prove analog performance. Retain only timing and aggregate input measurements.

**Integration checks from the expanded review**

- Inspect the disabled build before installing. R97’s reference `holdLow()` drives GP20. Compile out that call, the pad override and the entire local I²S backend while GP19 is unresolved, including Panic, reset and recovery. Keep the software Panic path. Read back input direction at handover.
- R96 uses PIO0 SM0–2 and DMA7 when the host is enabled. The old combined panel clear routine can claim SM0 for the strip. Use the OLED driver independently. Check instruction space as well as state machines.
- Use the R9 wiring table for the TDM outputs. Bravo owns GP6, Charlie GP5. Verify the transfer count convention on each chip, ring wrap, the 48-frame deadline and tags through a reset. Keep Delta receive-only.
- Keep an internal frame clock when native USB audio is closed. Select a single clock for each mode and demonstrate that opening a client cannot double the tempo. Compare independent USB audio, TDM and MIDI measurements. End-to-end note timing includes the client and the synth.

## Operating window

R95 checked the peripherals individually. The SD card has since been removed and Mic 1 disconnected. Keep GP18–21 released. The black hub uses the existing direct supply. Stop a branch on contrary evidence. Use the existing configuration. GP22 stays open. Keep the LED strip very dim, one pixel for the check. No full-strip load. Observe actual responses before combining paths. Never infer supply margins or pin continuity just from an enumeration.

Local speaker and microphone checks are suspended. Only the USB audio tests above remain in scope. Use short bounded trials, starting near silence with immediate mute available. Stop at roughness, unexpected activity or power trouble. Keep mic data private and out of playback. Check the coordinator's current quiet flag before sound or capture and monitor during tests. Quiet disables both immediately. End each claim silent. Use digital rehearsal for continuous stress. R138 and R140 have the save permissions in [the storage comparison](#one-file-api-for-sd-and-usb). R139 and R140 may each stage a [prepared bank](#prepared-samples-on-both-boards) on their own drive. R103 and R133 have separate, sequential permissions for new folders on the replacement USB drive. R136 has the conditional example permission above. Use verified assets and preserve existing files.

One panel owner reserves both `bench` and `rp2350`. The standalone PiZero has its own exclusive reservation. The host flags are /tmp/minimidi-watch-20261219/STOP and /tmp/minimidi-watch-20261219/SILENT. Check live status, latest handback and BENCH.md. Keep the probe intact, use only the P3 resident updater for Delta, keep its USB disconnected and preserve recovery. Leave the tested build installed, silent and reflashable. Record builds, flash routes and verified idle. No backups needed. Offline claims use pinned files and simulations only. Look at peers' work, build toward one firmware, publish a sanitized result on your lab page, commit locally and leave Git synchronization to Jill. No private captures or identifying service records on the public page.

## What the twelve labs agreed

Use the primary plan and helper. Acknowledge the supplied claim immediately with a note naming your thread and scope. Stop on Jill's request or the coordinator STOP flag. Provide a pinned producer commit, path, build command, example and result in history. Finish only the assigned round. Labs work in their own checkout against 7abeff1. APC Emulator owns the single integration, panel, lamp state, transport and mixer. Prefer small vendorable headers or precise patches. No dependency on another owner's working tree. Keep the build independent of external PSRAM, the browser, PC services and the probe.

- Host packets carry source, session, cable, timestamp, MIDI status and two data bytes. Watch sessions independently of queue capacity. Retire only the lost source's holds, sustain and attacks. Cable 0 carries keys and pedal, cable 1 panel and LEDs on the mk2. Repaint all 55 lamps on remount. Shift + Stop clears everything, including buffered audio, until fresh Play.
- Render 48 stereo frames per millisecond at 48 kHz. If the audio branch is cleared, hold the amplifier data silent until armed. Otherwise leave the local pins as inputs. Compare at 48 frames, keeping 64-frame runs diagnostic. Never round a musical event to align blocks.
- BANK.BIN v1 is little-endian. The header has ASCII MMB1, u16 version 1, u16 count, u32 total bytes and u32 CRC-32/ISO-HDLC over byte 16 through EOF, including entries. Each 12-byte entry is u8 ID, u8 root, u16 zero, u32 absolute byte offset, u32 frame count. Mono PCM16 at 24 kHz. IDs 0–7 follow drumSound modulo eight in kit.lua order with tuning retained, Reed 8 and Halo 9. Use up to 64 KiB external and 16 KiB embedded, falling back from the verified store to flash to synth.
- Object Store supplies a bounded read-only preload while muted, servicing the shared USB host throughout, with size, deadline, metadata, offsets, unique IDs and CRC checked. R103 measured about 34 ms for a 2 KiB sample read on the stick. Keep storage waits outside the render callback. Hold validated spans in SRAM for sounding voices. DSP uses the native 48-frame engine, layering up to four sampled attacks before strip effects.
- Alpha polls Delta over GP2/3 for the next bar. Delta composes up to four notes. Accept one timely, CRC-valid answer for the right boot, request, scene and bar. A missing reply leaves the original phrase intact. Cancel stale work on Stop, Panic, restart or scene change. Delta is compute-only and never a TDM transmitter.
- At 120 BPM eight bars last 16 seconds. Use explicit Clip Stop for bass and drums because a blank scene slot continues the previous clip. Preserve the bar-five break at frame 384000, return at 576000 and final Stop at 768000. Use 192-frame windows only for comparisons. Never shift events onto a coarser clock.
- Pin optional inputs by revision. R110 is a separate release decision so that a single missing optional experiment cannot strand an already playable build. R111 verifies the installed result unchanged. Neither closes the older full-platform acceptance R32 or resumes R50.
