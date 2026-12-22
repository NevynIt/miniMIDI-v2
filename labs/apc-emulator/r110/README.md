# R110 · APC Live on the wired R9

[Play card](PLAYER.md) · [Installed UF2](../artifacts/APC-Live-R110-weact_r80.uf2) · [Measurements](results.json) · [Live lab](https://ai.dweomyr.it/minimidi/apc-emulator/r135/#r110)

**R111 should leave this build in place.** Alpha runs APC Live R110 rev 6, built at 144 MHz from commit 73a793162773 on labs/apc-emulator. The card jacks were empty. Alpha produced the stereo signal and sent the USB packets. There was no listening, analog verification or microphone test. The hub had Bravo, a card and a stick. No physical APC enumerated. The power and data cables stayed in place. Reset tests with the PC client closed do not establish an independent cold power cycle.

## What worked together

One 48-frame clock drives the R105 band or R136 sampler at 48 kHz. K8, keys, pedal, the 55 return lamps, the OLED and Shift + Stop share the device. R96 stamps the session and R97 checks the Panic epoch before dispatch. The first fresh Play unlocks without launching anything. Panic stops pending starts, releases both engines and mutes queued output. GP10–13 and GP18–21 stay inputs under the R95 profile. The watchdog and native CDC BOOTSEL remain available.

The integrated player has two RAM save slots, two sampler slots of 20 cache pages each and no persistent writer. It runs the foreground browser and metadata code from flash. The compiler launcher places critical USB, audio and clock routines in SDK startup RAM. The linker reports 283,616 bytes of text and 412,344 BSS. BSS ends at 0x2007ee60, leaving 4,512 bytes to the main RAM limit after static storage, including the dedicated 7,168-byte music stack. This is linker headroom, not a measured stack watermark. Native USB provides two MIDI cables plus CDC. The external R112 card is the only audio output. There is no native USB audio, R133 module loader, SD, local I²S, recording to media or on-device sample preparation.

### Eight bars and optional hardware

A deliberate one-shot watchdog ticket starts a digital render six seconds after reset. The operator closed CDC before reset and reopened it after the 16-second performance. No PC MIDI, audio, clock or script drove the score. The four modes suppress optional paths in firmware. Nothing was physically unplugged. A subsequent normal reset rendered silence and selected flash.

| Restart | Host | Worker | Attack bank | Stereo CRC32 | Worst block |
| --- | --- | --- | --- | --- | --- |
| 0 | Off | Off | Flash | 2e57a821 | 1,111 µs |
| 1 | Off | On | Flash | cdca5ba3 | 1,124 µs |
| 2 | On | Off | Flash | 2e57a821 | 1,069 µs |
| 3 | On | On | Flash + USB Halo | 2d32d67c | 1,108 µs |

Each render had three blocks over 1 ms. The break and return landed at frames 384,000 and 576,000, with Stop at 768,000. Delta replied D5–A5–F5–D5 from a live request with four balanced gates. The USB bank supplied four Halo strikes alongside 109 flash strikes. Only the third bar changed versus flash with Delta. The eight bar checksums and all modes are in results.json.

The output test used the exact R112 UAC1 device and port, alt 1 OUT only, 48 kHz PCM16 stereo, divided by 128, with a 40 ms start guard. Two takes each produced 16,050 USB packets including 16,000 music packets. Both reproduced the R112 packet digest f4ced78e and R105 stereo cdca5ba3, with 713,467 nonzero left and 707,856 nonzero right samples after attenuation. Zero missed USB frames, DMA errors or underruns. ISO OUT has no device acknowledgement.

- The deliberate CDC cue sim-show used the connected Bravo session to exercise the local arm path. The PC sent no heartbeat or data while the score played. CDC stayed open as an emergency stop. Delta turned around in 624 frames. The worst render was 1,162 µs, with 22 blocks over budget. At least 12 blocks remained queued.
- The second take used native cable 1 Shift + pad 30 and the supervised heartbeat. Worst render 1,134 µs, 28 blocks over budget, minimum queue 12. A separate interrupted take stopped sending after Shift + Stop. A subsequent note produced zero PCM while locked. The local mk2 arm checks the full, live panel session and loses its lease on detach. That physical gesture still needs a real controller.
- On a separate bar with the resident SoundFont and card enabled, Bravo completed 24 MIDI events including six attacks. Its fixed picture oracle passed two deliberate 55-lamp repaints. Ordinary live pictures are different from those fixed patterns. Bravo's picture mismatch counter during live playback cannot validate musical colours. Native injection separately verified four kick peaks of 722, 1,449, 2,175 and 2,877, K8 83 → 86 → 83, three pedal holds and release, scene two, locked Panic and fresh Play.

### Read-only library

On the installed image Alpha indexed 940 entries including 67 SF2, 31 DSPRESET and 442 WAV files. Discovery is not compatibility. It verified the 11,164-byte NIGHT8/HALO.BIN at CRC32 788c0307 before decoding it. The optional audit verified both prepared XML files and all three U WAVs in M142A140 against R142 274649dc384f. The original patches and prepared material stayed on the stick. No recordings, raw serial traces, library paths or webcam frames are exported.

In the two-cable walkthrough, each list selection came from the pad route on the player card. The following times measure preparation after the last Enter. Both tests used key 60, once at velocity 46 for 140 ms and once at 101 for 2.1 s. The observations include release to zero active voices. The original stereo instrument cycles through different recordings, so velocity alone does not determine the duration.

| Selection | Load | Initial PCM bytes | Additional bytes for short / held | Peak for short / held |
| --- | --- | --- | --- | --- |
| SF2 53 program 0 | 232 ms | 20,700 | 0 / 0 | 1,355 / 2,975 |
| DS 77 range 48–75 | 825 ms | 20,472 | 1,696,674 / 1,382,592 | 575 / 1,256 |
| Prepared Loop | 98 ms | 5,120 | 0 / 0 | 607 / 1,333 |
| Prepared Small | 238 ms | 20,478 | 15,190 / 47,104 | 607 / 1,333 |

All eight trials met the render deadline. MIDI receipt to first nonzero PCM ranged from 0.158 to 1.900 ms before the card queue. Switching SF2 → DS → SF2 with sustain retained one old and one new voice each way. Both settled to zero voices, keys and pedal in observations of 16.44 and 16.01 s. A simulated unavailable file preserved the SoundFont, a fresh key played and retry reached DS. Three fresh camera frames per selection showed 819 and 815 pixels changing in the OLED region on the two transitions, zero between the two SoundFont views. The camera confirms visible change. The firmware reports preset identity.

The practical limit for this handoff is one streaming stereo note on the tested original, three prepared Small notes or the resident SoundFont phrase. The measured card trials used 283,938 bytes after note-on for one stereo voice and 74,754 bytes for the three Small zones. There were no missing frames, steals or refill failures. Avoid competing reads during a long tail. A preset can advertise reductions. Do not extrapolate R136 or R140 maximum polyphony to this smaller cache. Bank loading, a full score and heavy streaming were not run simultaneously.

## R111 operator reference

Use the current primary BENCH and R9-NIGHT rules under the assigned reservation only. Recheck STOP and SILENT. Leave the local paths disabled. The USB card requires the unchanged empty-jack panel and active observation. The scripts here check the R110 claim and document the completed run. R111 uses its own assigned operator and the following protocol.

- Identify Alpha by the exact handoff path 5-1 and full UID from the R131 inventory. Check the reassigned live ports first. CDC is 115200 baud with LF. Commands are lowercase except BOOTSEL. Use id, tree, state, band, panel, delta, bars, ui, route, meter and iso for readback. The USB product is APC Live R110. Never match just a serial device number, VID or BOOTSEL family.
- Cable 0 carries piano and pedal. Cable 1 carries panel Note On and Off pairs and relative CC48–55. Shift 98, Stop 81, Play 91, Record 93. Hold 98 through pad 28 for library, 29 for USB Halo, 30 for a bounded card SHOW. The top row starts at note 32 and bottom at 0. Use the card for positions. Route reports zero-based rows. Wait for phase 0 after opening each folder or SoundFont and phase 5 after loading a sound.
- For direct diagnostics, send play to unlock, live or library, then allow 50 ms for dispatch. In library, range 48 75 and load 53 0 or load 77 0 select the original loop and stereo sound on this scan. Use range 0 127 and load 4 0 or load 5 0 for Loop or Small. The numbers are scan positions and preset ordinals. Check ui before playing. Verify a fresh key, then check meter. A missing file leaves the previous instrument active.
- In live, flash or usb selects the attack layer while stopped. worker 0 and worker 1 disable and enable Delta on a normal boot. show starts the digital reference. clear resets the sampler and PCM trial counters, leaving cumulative band and worker counters intact. Check a fresh factory state for comparisons.
- With Panic latched and alt 0 closed, restart 4 resets normally and returns to silent, unlocked Live. The four test tickets above are deliberate digital starts only. They consume the request once. No card output is armed by a reset. After a masked test use restart 4. A powered hub missed its first exchange on two development builds after long host-off intervals. Rev 6 allows one retry before any device is addressed. The final restart matrix succeeded without exercising that retry. If discovery is absent, Panic and use restart 4 once. Keep flash if discovery fails.
- For an authorized supervised card check, sim-show is one finite local cue with Bravo present. The operator can send ! for immediate mute and follow with panic and mute. Native cardshow or card 2400 requires a connected CDC client and a single raw * heartbeat every 80 ms. Loss of lease expires after 400 ms. Card output has a hard time limit. Do not send periodic commands after closure. Check iso mode, alt, rx, under, misses, dma and closefail all zero. Finish in Panic, wait for closure, clear counters, then verify zero PCM, held notes, active voices and storage activity.

## Build and recovery

From labs/apc-emulator run these offline commands. No target is required.

    bash r110/build.sh
    cmp build/r110/alpha.uf2 artifacts/APC-Live-R110-weact_r80.uf2
    bash r105/test.sh

A fresh archive of 73a793162773 reproduced the exact bytes with Pico SDK bddd20f928ce76142793bef434d4f75f4af6e433, GNU Arm 12.2, CMake and Ninja. R101 generates the embedded bank and kit roles. R136's build extracts pinned R102/R112 e8289ff0df80, R134 and sampler e0f16135c36b, and R131 fc39c392808d from the shared Git database. It needs the TinyUSB dae3f9a366bf Git cache and the Adafruit 399479837efc tarball. For independent checkouts, R136_TINY_REPO and R136_PIO_ARCHIVE select those caches. R105 native reference and R135 fixture replay passed separately. The muted browser test covered the published rehearsal, navigation, sound, Panic and OLED recovery.

| Image | SHA-256 |
| --- | --- |
| Alpha rev 6, installed and verified | 22d83b1a9e0b60880b12e18082690adf7970862cbcd2bef2bd4a5ee923cdc628 |
| R105 preserved fallback, separate native stereo build | d36c614cc7a43cdfb33454f2ccfc689615622f42d2247d18ee897e6e2878f2a7 |
| R136 preserved standalone sampler build | e2765533a7668c2b6b9a198368c570f4db2514886af095b3b2fb140a627609dd |
| Bravo R102B rev 2, producer UF2 from 08b9bf3bc450 | a516f275594a37bc2f21eb13240fae981bc065c7c7ea061526c64d00ec086f45 |
| Delta Halo104, producer application UF2 from 2108a8d2c362 | 406acff2634e1e782680fe23820067ac121df9c91e01ad33e6d5847bf843c318 |

Only Alpha changed. The companion hashes identify producer images, with no flash readback on those boards. Leave Charlie, the probe and Bravo untouched. Delta uses only the P3 resident UART updater. Never connect Delta USB or overwrite its loader.

If later authorized to recover Alpha, use the directed logic in install.py and handback.py. Check the exact current UID and port before each operation. Stop and mute first. BOOTSEL via native CDC enters ROM. Recheck 5-1, full serial and RP2350B, then scope picotool to the current bus and device address for each verify, authorized load or reboot. The watchdog falls back to ROM after a hang. Do not replace the build in R111. This is a reduced R9 release and leaves R32 open.


## Release check

The exact UF2 passed targeted ROM verification. After reboot, Alpha rediscovered all four devices, finished the scan and returned to Panic on the flash band. A final 347 ms observation showed zero PCM, voices, keys, pedal or refills. Card mode and alternate were zero, mute on, no capture. Bravo was stopped and cleared. All clients closed and the primary probe idle check showed slot zero, no pending commands, four disabled bridges, SWD deselected and zero output enables and pulls. The physical release is recorded in the R110 ledger.

The operator sequence was install, audit, restart.py 0 1 2 3 4, local.py, mixed.py show bar small stereo kill, restart.py 4, walk.py separately with live, library and switch, camera.py and handback.py, then the primary idle check. The private logs under build/proof110 are inputs to evidence.py. Only its aggregate output is committed.
