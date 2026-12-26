# miniMIDI Crossing 1.5 for Android · R176

See the [offline quick guide](Manual.html) for installation, compatibility and examples. The signed ARM64 release updates org.minimidi.crossing versions 1.0 through 1.4 with the same key. Pocket remains separate. Only the Crossing player ships. The R170 build record and comparison describe the earlier baseline.

## Play without a controller

1. Open **Play**, tap **Enable sound**, hold C4 and watch the mint meter. Tap a slot to target the local keyboard. Use **Activate**, **Unload** or **Only this** explicitly. Choose Drums for eight banks of eight pads. Open song loads one of four arrangements. Voices grow on demand across the 16 project slots.
2. On **P85**, tap **Load split** and **Load kit**. Play the orange and mint keys either side of C4. Enable **Commands** to see Jill's chart. Hold Store and tap a preset. Swipe along the keys to reach the ends. MIDI 48–71 stays playable on the 88-key layout. **Remember** stores a profile by USB vendor and product if assigned, or Local A/B. The project carries its own profile.
3. On **APC** the second and third routing pads light up. Try the play key below the knobs. Choose Steps and watch the four-row beat change. The 32-step strip stays fixed. Tap a number to seek. Use Library to browse two banks of eight slots. The on-screen APC uses A while connected controllers use B.
4. **Tape** records MIDI on the APC track. For an audio print choose a duration, tap **New loop**, then play. Once committed, unload the source, activate another part and arm **Overdub**. Stop the loop before **Undo**. **Load streams** enables the Wood hit and Dusk stream on slots 15 and 16. The project supplies these alongside the synth parts.
5. On **Files**, Save As writes a private A or B snapshot. Save boot writes a separate fallback snapshot. Open boot recalls it. Recall or open a project to return stopped. Use Export MMP to take a copy elsewhere. Export before uninstalling or changing signing keys. If a file is refused, check the message and restore a complete copy. Crossing v1 restores the factory song. Press Panic, then Resume to clear a performance. Mute silences the output while transport and MIDI continue.

**Imports.** Pick a local mono/stereo PCM16 or PCM24 WAV, 4–192 kHz, canonical or R142 aligned. Alternatively choose a loose SoundFont or an R161 library MMP with its relative assets. For example, use the included deps/Full.mmp with Dusk.dspreset, Light.sf2 preset 2 or Ready/Prepared.dspreset. This adapter prints a single root at C4, velocity 103, with release at 3.6 s and a 4 s limit. It does not convert an entire multi-zone bank. The new WAV replaces Wood or Dusk in memory. Load streams to hear it. Large files require enough memory for decoding and project copies. Preserve the originals.

## MIDI and lifecycle

Enable sound for USB discovery. In **Ports** select the displayed Android ID and assign Keys, P85 or APC B. Match by VID/PID on reconnect. Duplicate models require explicit selection. Unassign before moving a role. USB takes priority over the same virtual input. APC B uses USB outputs 0/1 for keys/panel and input 1 for lights. Keys uses the first USB port for each direction. USB MIDI depends on Android host support and device power.

The Android MIDI service exposes four inputs and sixteen outputs. Connect an external app to Crossing Keys, P85 or the APC B pair. Patchbay output is distinct from APC lights and P85 outputs 2–15. P85 output 2 also mirrors to the assigned piano. In Ports set channel 1 to destinations `1,2` for two slots, or map a slot to output channels. Source 0 maps System. MIDI Thru preserves channels. Adjust six mono links into stereo Main independently. These are the Crossing project's rack, samples and return pairs. No input monitoring is enabled.

Enable sound starts a foreground playback service with a partial wake lock. Ports → End session or the notification ends playback. Focus loss silences output. Returning to a running service keeps edits. A fresh process restores Current stopped, then falls back to Boot or the factory project.

## Offline build and checks

Use Bash, zip, Python 3, Node 22 with Babel core and preset-env, g++ 12+, JDK 17, SDK 35, build-tools 35 and NDK r27d. Run from this directory. The handoff includes pinned dependencies. In Git, inputs.sh extracts them from local commits and the R161/R164 handoffs. Set PARITY to the directory containing those handoffs. inputs.sha256 checks the same inputs in both cases.

```sh
export SDK=/mnt/data/android-sdk
# Override JAVA_HOME, ANDROID_JAR, TOOLS and NDK for other SDK layouts.
bash build.sh
bash host.sh
bash client.sh
```

build.sh builds both APKs into out/. KEY selects a local test keystore with the Android test password. The default is ~/.minimidi-portable-test.p12. An absent key is generated locally. A new key changes signatures and cannot update an existing installation. No keys ship. The ARM64 and emulator builds use one manifest, DEX, controller, UI, project and C++ source. SDK alignment and signature checks run on both.

Use a disposable, offline, muted x86_64 emulator only for these test commands. The AVD here was API 28, 720×1440, with stock WebView 66. The UI script expects that screen, density 230, English and a fresh app. Its taps are coordinate based. Inspect the screenshots in out/ui.

```sh
# Start the local AVD in another terminal. No snapshots or audio.
cd /mnt/data/android-sdk/avdwork
source setup
emulator -avd pocket -port 5570 -no-window -accel off -gpu swiftshader_indirect -no-audio -no-snapshot -no-boot-anim -no-metrics -no-skin -read-only -no-sim -feature -Wifi
```

```sh
# From the release directory after boot
export PATH="$SDK/avdwork/platform-tools:$PATH"
export ADB_SERVER_SOCKET=tcp:localhost:5041 ANDROID_SERIAL=emulator-5570
adb shell 'svc data disable; settings put system screen_off_timeout 1800000; input keyevent 82; wm density 230'
bash probe.sh
python3 verify.py
adb install -r out/controller.apk
adb install -r out/Crossing-x86_64.apk
adb shell am start -W -n org.minimidi.crossing/.Main
sleep 8
# R170 session.sh and lifecycle.sh are historical coordinate replays.
# For R172 use the guide to change slot 1 to Brass, adjust level and add a step.
# Start Kit + Play. Mute, lock, background, recreate and unmute. Compare dumps.
adb shell dumpsys activity service org.minimidi.crossing/.Audio
adb emu kill
```

Probe.java runs through ART app_process and the exact JNI shared object from the x86_64 APK. It exercises the pinned replay in an isolated workspace and then drives the live adapter. exchange.cjs edits the Android project with R164 Node WASM. A new ART process reopens the result. Client.java is a separate Android app used only for the screen-off test. The R170 coordinate scripts predate the new controls and mute behaviour. See the [build record](build-record.md) for the evidence and gaps.

## Implementation

Native code owns rendering, APC and P85 state, scheduling, tape and project validation. The offline WebView is a local control surface. AudioTrack and MIDI callbacks serialize native access on Engine.class. The host timestamps short messages at the next available audio boundary. It retains running status, interleaved realtime bytes and explicit note-off velocity. Android driver timestamps do not schedule sub-block live offsets. Inputs are paired before the shared graph merge. Project swaps validate a candidate with its own immutable image before retiring the live deck. Storage operations can block rendering. Save between takes.

Adapted from Jill's Pocket Android prototype and the R154 WebView fixes at c9a3cf9. The pinned R164 player includes R156 through R161. The APC component preserves its MIT notice and uses the R154 DOM fallback. R161 supplies R134 library readers and the prepared test fixture. Native and controller notices are included in the APK and dependency tree.

For the WAV picker check, put deps/reference/Wood.wav in the disposable emulator's Downloads as R170-Wood.wav. Choose Files → PCM16 WAV → Downloads and tap that file. Enable sound, open Tape, load streams, and hold Wood and Dusk in turn. Use `adb shell dumpsys activity service org.minimidi.crossing/.Audio` to read digital peak and event counters. Mute afterward.

Run `bash bundle.sh /absolute/new/folder` after recording the results and committing. The export contains both signed packages under out/, the controller test APK, JNI comparison outputs, sources, pinned dependencies, screenshots and checksums. Run `sha256sum --quiet -c SHA256SUMS && python3 verify.py` before rebuilding. The signature key stays on the build host.


## Android 1.4 checks

Run `bash host.sh` and `bash mobile-test.sh` here. The first checks the Crossing reference replay. The second exercises the bundled bank, arrangements, larger recordings and dynamic voices. The Android build applies mobile-runtime.py to the shared player locally. The bundled Pocket tones use pitched C4 recordings. Older players can substitute other sounds or reject larger projects. Back up originals. Android memory, processing time and MMP field sizes still apply.

After building, run `CHROME=/path/to/chrome node touch-test.cjs` with playwright-core available. It drives the bundled keyboard, P85, Files, touch APC, Grid and service controls against a mock Android bridge. The phone saves drum levels independently of projects. Repeat the shared Crossing replay with unity levels. External APC B keeps its existing file commands.

## Drum calibration and General MIDI

Run `python3 bank.py` after the build to reproduce out/drum-power.csv. Peak covers each full sample. RMS uses the first 200 ms, in dB relative to full scale. HP250 is RMS after two cascaded 250 Hz high-pass stages, a proxy for lost bass on small speakers. These measurements precede the rack and user trims. Reset each bank at low listening volume before comparing. The new processing adds short pitched harmonics to the low drums, targets different energies by pad and softens peaks.

Files loads TimGM6mb.sf2 directly from the APK. gm.py indexes this exact bank at build time. The mobile rack plays its key zones, layers, loops, pitch and volume envelopes with the existing slot mixer. It omits SF2 modulators, filters, exclusive classes and send effects. External SoundFont imports retain the previous C4 adapter. New GM patches carry a TGM preset tag and older players may substitute a fallback. Replay with original Crossing content for comparison, then run mobile-test.sh for all kit trims and all 136 presets.

The unmodified SoundFont is from [Debian timgm6mb-soundfont 1.3-5](https://deb.debian.org/debian/pool/main/t/timgm6mb-soundfont/timgm6mb-soundfont_1.3-5_all.deb). Package SHA256 is 034abdfb296d9353433513dad5dbdcab46425ee6008fc02fe7039b46e75edc54. See content/GM for attribution, the editable SF2 and GPL v2 text.

## 1.5 recovery and arrangement

Current.mmp is an atomic private snapshot. A single worker batches edits and flushes pending work on pause. It retries while recording prevents serialization. The snapshot takes the engine lock during serialization, so large projects may interrupt playback. Files shows save status. Keep A, B, Boot and exported files as independent versions.

APC → Arrange scenes edits A–E without launching clips. Apply chain writes the same order to the eight SQP1 tracks. Set scene length changes all eight patterns in one row. R160 supports eight chain entries and R157 exposes five rows and 32 step cells. Other surfaces should replay the AEA and shortened pattern test in MobileProbe before adopting these controls.
