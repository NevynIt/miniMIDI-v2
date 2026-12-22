# Crossing v1 · Linux build record · 22 December 2026

## Common baseline

First coordinated set, with no prior nine-target release. Both Linux rows use [COMMON.md](inputs/R164/baseline/COMMON.md) including component pins, [requirements](inputs/R164/baseline/one-minimidi.md) at 8cd0528288160efd208dc3224f836f8e8f74dd8f and the unmodified player at 1b2d4337a27f7948a8b3abcedb1964254c9f8c37. R162 HAT is 06f5df3cfdfa092f1ab5790158b694cf2ecd76b1. The Linux source on labs/apc-emulator is **de5e96b377ed859e33008a7acfa70a7f894a70a0** in labs/apc-emulator/r169. REVISION in the export pins the handoff including evidence.

[Crossing.mmp](inputs/R164/reference/Crossing.mmp) generation 2 uses MMP1 with M164 v1, no migration. See [actions](inputs/R164/reference/actions.inc), [expected deliveries](inputs/R164/results/events.csv) and [fixture and output hashes](inputs/R164/results/baseline.sha256). Compare all 59 event records (absolute uint64 LE frame, cable, three neutral MIDI bytes) and 400,000 stereo PCM16 LE frames at 48 kHz at zero tolerance, before host buffering or resampling.

## Target results

All six grades are **offline CPU emulation**. The common harness and installed engine link the same player object. The Python supervisor and ALSA null test run on the Linux x86-64 host against each Arm executable. Physical results are untested.

| Target | Artifact, checksum and recipe | Environment and evidence | 1 Start | 2 Play | 3 Follow | 4 Render | 5 Recover | 6 Exchange |
|---|---|---|---|---|---|---|---|---|
| Linux Pi Zero | [armhf](crossing-armhf.tar.gz) · [SHA-256](evidence/packages.sha256) · [recipe](build.sh) | [ARM1176, VFPv2](evidence/armhf.txt) | Pass | Pass | Pass | Pass | Pass | Pass |
| Linux Pi Zero 2 W | [arm64](crossing-arm64.tar.gz) · [SHA-256](evidence/packages.sha256) · [recipe](build.sh) | [Cortex-A53](evidence/arm64.txt) | Pass | Pass | Pass | Pass | Pass | Pass |

- **1–2.** [Service replay](replay.py) and [Linux tests](session_test.py) check silent slot 1, audible local output, six logical inputs, two APC jack layouts, split piano, layered feedback, running status, kit and independent local views. Discovery uses disposable proc/sys trees. The playback probe opens only a private ALSA null plugin. MIDI output tests use intercepted short writes.
- **3.** Frames 47,999 → 48,000 and 71,999 → 72,000 advance the four-row view. The 32-step view keeps its origin. Both follow 32 → 1 and 24 → 3. Held edits survive as steps 4 and 8. The shared harness checks the exact edit targets. Both production replays compare the resulting score bytes. Simulated R162 inputs additionally cover editing, follow and Panic.
- **4–5.** Full native service replay matches the reference [events](evidence/armhf/events.bin), [PCM](evidence/armhf/take.pcm) and [generation 3](evidence/armhf/LinuxAfter.mmp) on both CPUs. Includes overdub, undo, fourth load refusal, retained notes, loss, release, retry and Panic. The Linux test also requests overdub mid-lap, retires held notes on unplug, rebinds by serial and keeps a lost playback destination muted.
- **6.** [Exchange](exchange.py) runs Zero → Zero 2 W → Zero and the reverse. Each receives generation 3, edits slot 1 to Hybrid, returns [generation 4](evidence/arm64/LinuxReturn.mmp) identical to the Node WASM edit, reopens stopped, then plays its take. Both native harnesses also read the opposite WASM return. R164 constructs a valid missing-Dusk project and verifies the error and restoration. The supervisor separately rejects corrupt input without replacing live state or the validated startup choice.

## Reproduce

From the staged R169 directory run the following. In a checkout the original R162 and R164 exports under /mnt/data/miniMIDI-parity supply the same inputs. Set PARITY to override. The [pinned manifests](pins.sha256) verify the selected snapshots by content. The [cross environment](env.sh) uses ZERO_WORK (default /mnt/data/zero-work) with the R147/R150 GCC 12.2 cross sysroot, ARMv6 startup objects and Pi armhf runtime. Use Linux with Bash, GNU tools, Python 3.11, libasound, Node and the kit's QEMU user 7.2.22. No Pi image, personal configuration or credentials are required to rebuild the binaries.

~~~sh
sha256sum --quiet -c SHA256SUMS
bash build.sh
(cd build && sha256sum -c ../evidence/packages.sha256)
cmp build/armhf.log evidence/armhf.txt
cmp build/arm64.log evidence/arm64.txt
~~~

Both packages stage a private service without enablement. The archive test installs and removes each under a temporary root, compares the executable, checks a silent launch, refuses the wrong ABI and replacement, and preserves existing application, network and project sentinels. [Install, controls and rollback](README.md) cover each userspace. Run bash export.sh with a new absolute destination from a clean lab checkout after testing to stage another handoff.

## Resources and differences to carry forward

| Target | Archive bytes | Engine bytes | ELF text / data / BSS bytes | Player bytes |
|---|---:|---:|---:|---:|
| Linux Pi Zero | 192755 | 200972 | 157073 / 3404 / 13478104 | 86496 |
| Linux Pi Zero 2 W | 195501 | 240784 | 166823 / 4464 / 13480176 | 87400 |

BSS includes two 4 MiB project banks, two players and three tape work areas of 800 × 2,048 bytes. These are static reservations. Python memory, ALSA buffering, real RSS, CPU load and reliable live polyphony are unmeasured. Both retain six voices and three rack pages. The comparison uses 48-frame reference blocks and up to 240-frame service blocks split at exact action boundaries. Live MIDI is sampled per block. The ALSA request is 40 ms, with no measured latency claim.

| Target and check | What the player experiences | Evidence and cause | Workaround | Owner and next verification |
|---|---|---|---|---|
| Both 1–3, 5 | No physical confirmation of USB timing, audio, HAT, hotplug or boot | Simulated inventory and GPIO, [offline device trees](evidence/pins.txt), [R162 wiring](inputs/R162/WIRING.md). Stock HAT collides with PCM on BCM 19–21 on both boards | Headless default, use USB audio, leave HAT off with PCM | Linux owner to commission each board and verify systemd, recovery and real USB under load when authorized |
| Both 2, 4 | Panel feedback goes to the APC. Key colours are available to the local client. No physical strip driver, external MIDI Thru or general-purpose audio graph editor in this adapter | Fixed R164 roles, one stereo playback endpoint, no capture or dedicated outbound instrument binding | Prepare routes, controller profiles and effects in a compatible project, use panel controls and channel masks | Linux and shared player owners to extend physical endpoints and validate live scheduling |
| Both 4, 6 | Up to eight seconds of RAM tape, 4 MiB total project. No raw SF2 or Decent Sampler importer, background removable-library browser or automatic travel project conversion | Fixed Linux banks, embedded Wood and Dusk, private local project directory and separate local boot name | Use prepared MMP1 media, save before power loss, transfer files between performances. Keep travel libraries with the existing service | Linux and storage owners to exercise larger prepared libraries and file-backed tape |

Offer these two archives together for the Crossing v1 offline comparison. Leave the existing travel startup in place pending physical qualification.
