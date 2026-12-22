# miniMIDI Pocket 0.3

[Download the signed ARM64 test APK](../web/pocket/miniMIDI-Pocket-P85-R154.apk) · [R154 verification and screenshots](evidence/R154.md) · [Local Pocket preview](http://127.0.0.1:8154/minimidi/apc-emulator/pocket/)

Run `python3 serve.py` from this folder to preview the checked-in release on port 8154. The preview serves the player, APK and a local Labs return page. The shared APC workbench on port 8103 is managed separately. After building WASM and running `python3 pack.py`, use `python3 publish.py` to refresh the browser snapshot with the verified R154 APK. The script checks the APK digest and bundled UI before staging both files in `../web/pocket/`.

[Open Pocket in Labs](https://ai.dweomyr.it/minimidi/apc-emulator/pocket/) or open the single-file miniMIDI-Pocket.html in a modern Chrome browser. Start at low volume and tap **Enable sound**, then hold Dm7, G7, Cmaj7 and Am7 in order. **Band** toggles the backing tracks. **Demo** replaces current edits with the eight-bar show. **Stop** ends playback. **Reset** silences notes and resets the band and edits.

### Playing

- **Play** changes the Keys row in the MIDI patchbay to a single destination. Use the eight parts, chord pads and chromatic keyboard. The hardware-style APC pages also let you patch several parts to Keys.
- **APC** embeds the existing APC Key 25 mk2 component, including two octaves, 40 pads, eight relative knobs and feedback. Select a page or tap Shift. Use the Play page for drums, Scenes for clips and Steps to edit.
- **Grid** enlarges the pads and shares the same controller page as APC. **Mixer** controls eight independent track levels and mutes.
- **Sample** plays a glass pluck or one user-selected PCM WAV from C4. The sampler reads up to 20 seconds, mono or stereo, 8–192 kHz, 16 or 24 bit. It mixes to mono and resamples to 48 kHz at 16 bit. Eight independent sample voices have linear interpolation and a brief release. Sample keys feed a separate final mix and bypass the band mixer and effects. The APC keys play the band. Sample libraries, streamed long files, microphone capture and persistent user saves are outside this build.

The web player uses an AudioWorklet. Host the standalone HTML over HTTPS or localhost. Sample data stays on the device. Both players are foreground experiments. Muting, backgrounding or opening Android’s file picker can restart the engine and discard edits. Loading the demo also resets the song. The selected sample remains available in the running page. There is no background playback service.

### Android

Use miniMIDI-Pocket-P85-R154.apk on an ARM64 Android test device. The [R154 verification](evidence/R154.md) covers the locally signed org.minimidi.portable version 0.3 (code 3). Use a current Android System WebView. The APK requests no permissions. The picker grants access to the selected document. The web interface is bundled, network loading is disabled and the page sends commands to native C++ via a small Java bridge. AudioTrack and the existing single USB MIDI device support run natively. There is no requirement to connect anything. If the WebView fails or does not initialize in 30 seconds, the compact native screen offers notes, transport, 40 pads and page selection. It omits sample import and full APC graphics.

### Reproduce

On Linux x86_64 use JDK 17, Android SDK 35, Build Tools 35, NDK r27d, Bash, GNU binutils, zip, Node, Python 3, Emscripten and g++ 12 or later. Set paths as needed.

```bash
export JAVA_HOME=/path/to/jdk-17 SDK=/path/to/android-sdk
export ANDROID_JAR="$SDK/platforms/android-35/android.jar"
export TOOLS="$SDK/build-tools/35.0.0" NDK="$SDK/ndk/27.3.13750724"
source /path/to/emsdk/emsdk_env.sh
npm install --no-save @babel/core@7 @babel/preset-env@7
bash wasm.sh
python3 pack.py
bash test.sh && node test.cjs
bash bench.sh
bash build.sh arm64
bash build.sh x86_64
```

The test key stays in the builder's home directory. A rebuild with a different key needs a fresh install. Skip the Android steps for web only. The standalone page is out/index.html. The controller retains its MIT notice. The renderer is the R101/R105 Linux snapshot from the original Android prototype. Host tests use JNI and the original CLI as a reference. Run check.py with Python Playwright and Chromium after packaging. Run bridge-check.py after check.py for a mock Java bridge and local navigation test.

### Evidence and limits

The host CLI, host JNI and WASM produced identical stereo PCM across all 768,000 frames. A separate six-run desktop test of the 16-second demo gave warm medians of 33.02 ms native and 36.67 ms WASM with the same status checksum. This excludes audio device, UI and startup costs. The native compiler was g++ and WASM ran in Node. Browser tests in Chromium exercised sound, notes, part selection, transport, the virtual controller, LEDs, mute, local WAV imports and view switching from the hosted and file builds. The package checks covered signatures, 16 KiB alignment and the absence of requested Android permissions. The Android 15 software emulator had System UI stalls and WebView renderer crashes during development. Full Android WebView operation, real audio latency, file picker behavior and physical USB remain unverified on a handset.

The final x86_64 build displayed the APC surface on a software Android 9 emulator after the bundled controller was transpiled. Tapping Enable sound and Band produced updated transport state and pad feedback from native code. Older WebViews can have crowded legends, especially around the knobs. Emulated audio output was disabled. The Android 15 crash fix and automatic fallback have not been verified there.
