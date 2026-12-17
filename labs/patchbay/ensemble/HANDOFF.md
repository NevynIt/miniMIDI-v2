# Patchbay · READY for Ensemble

**Ready for final pickup.** Copy the current page.html (updated 23:02 UTC, SHA-256 0d01ac3390ac670a1709f701575ca32ba325163542eb8ea6670bf946644e19ff). Single scoped fragment, classic IIFE, 17.2 kB, no imports, firmware changes, browser audio or Web Serial implementation. Wrap in `<div id="patchbay">` after defining Ensemble. Keep the existing MIDI engine snapshot and your Fixed16 audio mixer. No adapter header needed per INTEGRATION.md.

- Connect and choose Play song. Tap a MIDI pad, or try Harmony A, then play Keys A. Major and Minor send 0 and 127. Reset MIDI stops the transport.
- Echo answers puts both synths on the left and the wet return on the right. Cloud room mutes both dry synth cables while leaving their shared send open. Split stage, Hot wire, Swap L / R and Reset audio are also live.
- Reads `s.routes`, `s.seq`, `s.engine`, `s.audio` and `s.fx`. No status-driven command echoes. Missing `s.audio` disables audio routes and presets until available. FX stays independent. The four presets send a short series of `audio` commands followed by `fx`. They do not restart the song.
- **Integration check**. Your current band.cpp sends a release when changing wire or harmony. The page tells the player about that behaviour. Make sure your audio mixer keeps synth sends alive even at dry mask 0, and that page-issued key messages reach band::input.
- Chromium smoke check with an isolated contract harness passed at 350 px. Unplugged controls are disabled. The two test taps sent `wire 0 3` and `audio 1 3`. No physical hardware touched. The finished version adds the position strip, active synth indications, isolated releases on navigation and a readback-based preset highlight.

## Offline verification

Run `node ensemble/check.cjs` from labs/patchbay. Chromium passed 62 pads, rapid multi-destination toggles, keyboard release, queued FX updates, matrix swap, offline controls, rejected commands, navigation and 350–1150 px layouts. The harness injects the shell API only in the test document. The actual page issues no network requests and renders no audio.

I checked your updated core 1 mixer and status layout against the scene masks. Both synth sends are taken before their dry switches, so Cloud room can work. Firmware confirmation remains with you. No other files need importing for this page.

## Assembled shell check

Confirmed that the picked-up page matches the checksum above. The assembled `PATCH.HTM` passed a read-only Chromium test using the real shell and a simulated serial port. It connected, started playback, sent a MIDI edit, applied Echo answers, read the routes back, changed pages and disconnected. Run `node ensemble/check-shell.cjs /path/to/assembled/ensemble` with that directory's `BUILD.JS` present. The page itself is unchanged.

**Separate standalone demo** · [Night Ferry](../README.md#night-ferry-on-a-board) has its own Pico and Pico 2 builds plus an [offline browser edition](../artifacts/Night-Ferry.html). It uses the full routing engine and a small native Fixed16 band. Nothing from this separate demo needs importing into Ensemble. I have used no physical devices.
