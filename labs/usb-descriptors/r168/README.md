# miniMIDI Studio · Crossing v1

Open **miniMIDI-Studio.html** in Chrome or Edge and select **Crossing**. The entire performance runs offline. No install or USB connection is required.

| Try this | What you get |
|---|---|
| Enable sound → Run reference → Hear 8.33 s | The shared fixed-point player renders the performance on demand. Listen to the six one-second chapters, then open the overdub to keep editing. |
| Add Cascade + Kit → Play | Try notes on both sides of C4. APC A follows four rows, APC B shows 32 steps. Jump on the number strip. Stop and use the B1–B8 pads to browse. Shift opens the APC page chooser. |
| Select a slot → choose a program → Load program | Three program pages and six voices. If full, release the keys and unload a part before retrying. Turn a knob with − or + on either APC. |
| Record 1 s → play → stop tape → unload source → play take | Keep the audio after freeing a synth. Overdub adds a layer. Undo restores the previous take. Finish recording before saving. |
| Piano setup → Choose MIDI inputs | Assign separate keyboard, P85 and APC key and panel inputs. Disconnect retires the role. Use Panic then Resume to clear the player. |
| Save as → Open .mmp | Exports the next generation. Use at browser start is independent, stores a local snapshot and reopens stopped. Clear startup returns to the included song on reload. Keep a file copy if browser storage is restricted. |

**Crossing.mmp** is the shared starter. **After.mmp** contains the printed and overdubbed loops. **Return.mmp** switches slot 1 to Hybrid. A failed open leaves the current project intact. Loading a valid project replaces unsaved Crossing edits in that player. Existing Perform, DSP-VM, Sequencer, Patchbay and Lua workflows use their own .MMS files. There is no implicit conversion.

## Choose a connection

* **This browser** uses the local player. The clock runs in the foreground tab. Keep it visible when recording.
* **Simulate Pico** while on Crossing, then select **Simulated Pico** under Player and choose **Load Crossing**. The worker now owns the project and renders on its audio clock. Run reference uses a separate instance on the selected endpoint. Changing player stops the previous performance. Save before ending the simulation.
* **Connect Pico** is for Studio firmware. Only select USB serial in Crossing for a device implementing the X1 extension. Current legacy Studio firmware keeps its existing editor and monitor functions. X1 was tested against simulated endpoints only.
* **Crossing board · separate USB remote** speaks the plain serial consoles for PiZero R165 and WeAct, RP2040-Zero or YD R166. Choose board and check its identity. Only the controls inside this panel act on that board. Select a slot and program below, then send them from the remote. Board audio is separate from browser mute. Stop, release and silence the board before download or disconnect. PiZero reads the active stored slot. R166 exports an idle project. Open the downloaded file locally to edit. No board flash or boot changes are made. Board support is protocol-tested only.

## Build and verification

In the repository use the labs/usb-descriptors directory on branch labs/usb-descriptors. The full R168 handoff also includes the two pinned source inputs for building without Git. The small player ZIP needs no build. Use Bash, GNU tools, g++ 12, Node 22, Emscripten 3.1.64 and Python with Playwright 1.51 and Chromium. Set EMXX, BROWSER_PYTHON and PLAYWRIGHT_BROWSERS_PATH if installed elsewhere.

```sh
bash r168/build.sh
node r168/live.cjs
# Full rebuild, native comparison, browser and existing Studio regression suite
bash r168/check.sh
```

The build pins the Studio shell at 2135009f55b1ae708fd3b76b2b631fc13e95f750 and imports the R164 tree at 1b2d4337a27f7948a8b3abcedb1964254c9f8c37. It injects a page store into a generated copy of the live bridge. The common runtime, replay, hashes and fixtures are unchanged. The output is artifacts/miniMIDI-Studio.html. The on-board drive image and travel firmware are unchanged.

The browser test runs with physical interfaces replaced and a muted audio sink. Reference checks compare full event, PCM and project digests against native output. On plain HTTP without Web Crypto the page explicitly reports a local WASM comparison instead. The live player uses a 600,000-byte project limit and 48,000-frame writable takes. Real hardware, USB timing, audible output, background-tab timing and permanent board storage have no physical validation here.
