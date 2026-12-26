# Crossing 1.5 Linux release · 24 December 2026

Previous Linux release R169 83bc14f. Shared requirements miniMIDI-v2 5229c4c040f8287f947511c8edb7b0ec89a61dc7. Android labs/android 121a2e1a6ea77d1d3e49c4926d4a2a26d7cf8838 via [R178 full player](inputs/R178/README.md) e4403975a5b718bed2afca6520cfd105033ae080. [Changes since R170](inputs/R178/android-delta.txt) include R172 independent monitor, R173 dynamic voices, Pocket and tape, R174 trims and Files, R175 balance and GM, R176 recovery, mixed parts and scene order. [HAT R162](inputs/R162/WIRING.md) 06f5df3c. Linux source labs/apc-emulator/r180 ad797adea2c254b2fa3195e4349c4f8392dd17aa plus tests at 9760c04c0b0bac07a4fbf533afc7c7792c3d0825. REVISION pins the handoff.

Use [MMP1 Crossing](inputs/R178/pack/Crossing.mmp), [actions](inputs/R178/actions.inc) and [input manifest](inputs/R178/SHA256SUMS). No conversion. The full common replay runs before bank installation on each CPU. It compares all 59 ordered deliveries, 400,000 frames of 48 kHz stereo S16LE and After.mmp with Android host gold at zero tolerance. The packaged engine links the same object with the Android control layer and both banks. Its separate service test uses QEMU, native host Python, synthetic ALSA inventory and MIDI, intercepted panel output, ALSA null and simulated HAT key masks. No physical or live OS commissioning.

| Target | Artifact, checksum and recipe | Environment and evidence | 1 Start | 2 Play | 3 Follow | 4 Render | 5 Recover | 6 Exchange |
|---|---|---|---|---|---|---|---|---|
| Linux Pi Zero | [armhf](crossing15-armhf.tar.gz) · [SHA](evidence/packages.sha256) · [build](build.sh) | [QEMU ARM1176](evidence/armhf.txt) | Pass | Pass | Pass | Pass | Pass | Pass |
| Linux Pi Zero 2 W | [arm64](crossing15-arm64.tar.gz) · [SHA](evidence/packages.sha256) · [build](build.sh) | [QEMU Cortex-A53](evidence/arm64.txt) | Pass | Pass | Pass | Pass | Pass | Pass |

## Carryover and scope

- [Linux tests](test.py) cover silent startup, six roles, hotplug with held pedal and notes, partial writes, simultaneous notes, APC monitor toggle, four mixed arrangements, backing, all 136 GM choices, 16 parts and 64 active voices, trim, mixer, macro recall and confirmed paste. HAT masks exercise play, edit, page follow, wrap and Panic. Shared replay checks 4 → 5 and 8 → 9, held edits, jump, Detail and wrap. Service controls exercised every length 1–32 in each scene, an eight-entry order, mute with live MIDI and mix change across AEA and restart of AAEEA with Violin.
- A ten-second print, queued overdub, save, reopen and undo ran on each. The full player admits the fourth part that v1 refused. [Capacity test](capacity.py) separately checks Linux's 60-second recording cap, note survival, unload and shorter retry, failed unfinished save and Panic. No forced heap exhaustion. [Android host probes](evidence/jni.txt) separately cover 64 distinct drum attacks, balance, imports and stream overlap.
- [Exchange](exchange.sh) copied each Linux service save into the pinned Android JNI host. Exchange.java retains its original hardcoded WASM log label. Its actual inputs here were [ARMv6](evidence/armhf/AAEEA.mmp) and [ARM64](evidence/arm64/AAEEA.mmp). Both Android edits returned identical [Viola projects](evidence/arm64/Android.mmp) with mix 85 and AAEEA 8/16. Both reopened stopped and played. R178 replay covers missing Dusk and restoration. Local invalid loads retain the previous deck.
- The private socket test includes navigation-independent playback, Panic and shutdown. HAT and APC use the same deck. Physical APC A adapts Android touch Files with double confirmation, B keeps the original gestures. Touch sweeps, labels, fullscreen, Grid and visual knob drawing do not apply to these headless builds.

## Build and resources

Verify the export with **sha256sum --quiet -c SHA256SUMS**. Run **bash build.sh** in a writable copy. Use the R169 Linux x86-64 kit at ZERO_WORK (default /mnt/data/zero-work) with GCC 12, Pi ARMv6 startup objects, both sysroots and QEMU 7.2, plus Python 3.11, libasound, GNU tools, g++ and JDK 17 via JAVA_HOME. The export includes [pinned inputs](pins.sha256). In the checkout BASE and HAT_SRC select the corresponding R178 and R162 trees. The archive test stages installation, starts the extracted executable and removes the package in a disposable root. See [operator guide](README.md) for individual install and rollback. Preserve original Pocket WAVs and generator under inputs/R178/android, MIT notices and separate TimGM GPL-2 source SF2 and notices in pack/GM.

| Target | Archive bytes | Engine bytes | Player bytes | ELF text / data / BSS |
|---|---:|---:|---:|---|
| ARMv6 | 7010903 | 367936 | 2044232 | 316956 / 3500 / 4108 |
| ARM64 | 7015928 | 444128 | 2045192 | 329955 / 4608 / 5312 |

| Targets and checks | Difference and cause | Workaround | Owner and next test |
|---|---|---|---|
| Both 1–5 | Heap-backed voices, two decks during swaps, 10 ms control blocks and 40 ms requested ALSA buffer. CPU deadline, RSS, systemd reboot, network recovery, actual HAT and USB untested | Keep original travel startup, use USB audio without HAT until checked | Linux owner to measure latency, load, permissions and device recovery on each board |
| Both 2, 4, 6 | One monitor, no general MIDI output adapter, physical light strip or direct Android WAV, SF2 or Decent Sampler importer | Use prepared projects and included banks, panel feedback and local lights query | Linux owner to validate outbound routing and import workflows |
| Both 4–6 | 32 MiB projects, RAM prints up to 60 seconds. Idle checkpoints can lag edits and unfinished takes are excluded | Finish takes and save named files before replacement or power loss | Linux owner to test interrupted writes and larger media |

Offer both as offline-tested 1.5 packages. Keep physical qualification separate.
