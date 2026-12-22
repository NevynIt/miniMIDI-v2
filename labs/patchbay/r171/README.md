# Crossing v1 · R171 reproduction

Open index.html at the top of the extracted release folder. Keep the directory structure intact. The matrix gives the environment for every result. The adjacent build-record.md separates additional environments, blockers and next checks. Start silently in R164/bin/Crossing.html or R168/artifacts/miniMIDI-Studio.html. The review does not install firmware or enable services.

## Check the package

From the extracted folder on Linux run the following. Checksums cover the distributed files. The seven input manifest hashes in review/pins.sha256 are also tracked in labs/patchbay/r171.

```sh
sha256sum --quiet -c SHA256SUMS
sha256sum -c artifacts.sha256
sha256sum -c review/pins.sha256
node review/index.cjs .
```

## Repeat the offline tests

Use the lab's Linux x86-64 build environment. The packages carry source inputs, not SDKs. The tests use Bash, coreutils, unzip, Node 22, Playwright Chromium, Python 3, GCC 12, CMake, Ninja, Arm GNU Embedded, Unicorn 2.1, the Pico SDK at /opt/pico-sdk, Emscripten at /opt/emsdk, /opt/browser-venv, the QEMU and Linux cross tools in /mnt/data/zero-work and Android SDK, NDK r27d and JDK 17 in /mnt/data/android-sdk. See each target README for exact tool paths. UNICORN_PATH can point to the local emulator module. No downloads or mobile signing keys are required.

From the extracted folder run

```sh
bash review/rerun.sh "$PWD"
```

The same command from labs/patchbay/r171 is `bash rerun.sh /mnt/data/miniMIDI-parity`. The script validates the pinned manifests, copies R164–R170 to new temporary storage, then runs the owners' public offline recipes and the independent comparisons. A second argument selects a fresh writable scratch directory. Keep the printed scratch directory for the logs in log/. The committed evidence replaces two local path prefixes with SCRATCH and REVIEW. Addresses, timings and browser polling counts may vary. Hashes of the events, digital PCM and two project generations must match exactly.

- R165 and R166 rebuild firmware and run simulation and partial Unicorn tests. ARM hardware boot, real drivers and IRQ timing remain untested.
- R167 runs two output-disconnected Chromium clients in a loopback WebSocket room from the supplied ZIP. R168 builds and tests the actual HTML with a muted browser, simulated serial and disconnected audio. compare.py separately runs each extracted WASM checker with 73-frame requests.
- R169 runs both Linux packages under CPU emulation, with disposable device models, mocked GPIO and a temporary install root. transfer.sh opens the Android emulator export with the extracted ARMv6 executable. Host JNI reopens the Linux edit and saves after undo. The existing Probe text says “WASM return” for any generation 4 input. The R171 transfer uses the Linux-produced bytes and explicitly checks the return against the pinned WASM result.
- R170 validates both signatures and ELF alignment, rebuilds both native libraries and runs host JNI. The existing Android 9 emulator logs, ABI checks and digital files are supplied evidence. No emulator or physical phone is started by this script.
- follow.cpp checks the shared HAT implementation. Follow.java advances the Android host engine by render blocks through 4 → 5, 8 → 9 and wrap, then supplies JNI snapshots to the packaged view for views.cjs. Studio runs its own clock. See the Room, Linux and controller runs for held edits on both APC layouts. Mocked screens and packets provide no physical LED evidence.

## Source and release assembly

In a local miniMIDI Git checkout with the pinned commits available, run `python3 -B provenance.py /mnt/data/miniMIDI-parity` from the r171 folder. It compares all 67 runtime and fixture files, both requirement files, source ancestry and the six handoff records. The R168 staging script adapts relative links when moving the record. The verification applies exactly those substitutions.

Run `python3 -B release.py /mnt/data/miniMIDI-parity /path/to/new-folder` in the same folder to render the HTML and Markdown from catalog.py with the committed evidence. The destination must be new. Use `node index.cjs /path/to/new-folder` to validate the links. The final package adds REVISION and SHA256SUMS after the local commit. The input folders stay unchanged.

The release decision covers the first Crossing v1 set only. No physical deployment, target timing, internet service or upgrade of an existing travel installation is approved by this review.

From a committed checkout, `bash stage.sh /mnt/data/miniMIDI-parity /path/to/fresh/R171 /path/to/fresh-review.zip` automates packaging, index checks, the final manifest and ZIP test. Supply absolute output paths. The script refuses existing destinations.
