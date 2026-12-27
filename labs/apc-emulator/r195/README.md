# R195 · Circuit duet

[Play on Labs](https://ai.dweomyr.it/minimidi/apc-emulator/circuit/) or open Circuit.html offline. No controller needed. The hosted APC index links to Circuit duet. Local Web MIDI input is optional. This experiment sends nothing to hardware.

1. Choose Tracks and USB, enable sound and play. The simulated Circuit generates the notes and clock. Change a step, then move Drive. Reed follows, with no return message.
2. Tap APC K1 +. The applied value returns to simulated Synth 1 on CC80. Browser Brass can change all three controls. A dash means no value has been sent to this receiver. Stop on a held note.
3. Switch to Rhythm DIN. Repeat with part 1 controlling Reed and part 2 receiving CC25, 27 and 29. Change ports mid-phrase. The notes release, the edits stay, and playback stays stopped.
4. Choose one or both original ZIPs, an NCS file or a Pack folder. See [R203](../r203/README.md) for ZIP limits and automatic first-block selection. Select a pitched Tracks block or a Rhythm block and press Preview selection, then Play. For example, try the first factory project at block 0. No automatic start. The model selector resets the example. Folder limit 2048 entries, selected file limit 200000 bytes. Standalone Tracks current patch SYX and 340-byte CPB candidates are inspection only. No writes, uploads, downloads of vendor assets or device access on load.

## For R198 and R199

Use circuit.mjs with one Circuit per distinct input binding. Pass complete timestamped messages after USB packet or DIN stream decoding, including separate realtime messages, via input({port,bytes,time}). Port is an opaque endpoint ID and time is monotonic milliseconds. No scanning by model name. Bind a distinct receiver ID in the caller if USB and DIN port pairs differ. Reconnect with a fresh object after disconnect. Tick watchdog even in silence. The UI binds only one input at a time. Never use Thru as another input for the same instrument.

Provide host.key(pitch,velocity) with 0 for release, host.release() for this source only, host.set(index,value) and host.values() returning applied drive, tone and level. The Reed bridge reuses R94's third keybed and browser revision checks. Do not share that keybed ID with a second note source. APC panel CC48 ticks, browser presets and Circuit controls reach one WASM instance. Wrap committed local edits in local(action,time) to emit deltas only. Incoming writes never call local. The receiving bank is deliberately separate from the sending lane. It models intended parameter delivery, not acknowledgement. Disable any route that maps that bank back to the control channel. Port or channel remapping needs explicit user binding. No loop suppression based on elapsed time.

System transport is separate from voices. Circuit leads by default. Pattern is the synthetic external source, not a second local backing sequencer. The follower has no notes of its own. The one-bar strip follows six MIDI clocks per sixteenth. Incoming notes remain independently playable with transport stopped. On 500 ms clock loss, Stop, seek, disconnect or page hide release only the Circuit source. Global Panic explicitly releases all. For the reverse role set leader to miniMIDI and call system('miniMIDI',bytes,time) from the owner's actual transport. The adapter rejects competing clock sources. The browser demo only uses Circuit as leader. Neither role schedules inside DSP.

Use session.mjs for the read-only local phrase preview. Tracks uses R188 b88efb9 first active slot by mask per step, Synth 1/2 or MIDI 1/2. Rhythm uses R189 31d6b49 tentative eight-byte records, one hit per nonzero mask. Indexes are zero-based. NCS structure has evidence, musical interpretation is provisional. Raw pitch is used without octave correction. First 16 steps only, 120 BPM straight, fixed four-tick gate, original selected velocity. No chord tails, probability, ties, ratchets, swing, launch state, automation, default sample lookup, flips, synth reconstruction or chain playback. Reed is explicitly an audition instrument. Original audio assets are unnecessary. Nothing is written back. Size, magic, version and selected note checks cannot identify all variants. This is not a Pack validator or a fidelity claim.

## Replay

From labs/apc-emulator/r195 with Node 22, Python 3 and Playwright Chromium, or from the staged source/r195 folder with sibling web resources, run

```sh
python3 make.py > Circuit.html
node test.mjs
node browser.cjs Circuit.html
python3 packs.py
node sessions.mjs
node hosted.cjs http://127.0.0.1:8103/circuit/
```

The hosted test expects the APC lab server (make serve from the lab root, or serve web on port 8103). For a gallery at apc-emulator/circuit/index.html run python3 make.py --gallery. The page embeds the R94 WASM and shared preview. No CDN. Test inputs paper.ncs and synthetic.ncs are the original synthetic fixtures from /mnt/data/Circuit/R188 and R189. The archive checks expect R187 7846e4d inventories under /mnt/data/Circuit/R187 and the two public ZIPs under /tmp/minimidi-circuit. Obtain [Tracks](https://support.novationmusic.com/hc/en-gb/article_attachments/7043146414738) and [Rhythm](https://support.novationmusic.com/hc/en-gb/article_attachments/4402780979986) directly. Do not redistribute Packs. See MIDI.md for sources and hardware boundaries.

The deterministic test uses the R94 48 kHz stereo PCM16LE renderer, 64-frame blocks, timed to the nearest block, one bar including the downbeat at wrap and 480 release blocks. Hash all 126720 stereo frames. The browser is an interactive approximation, not a jitter benchmark. Process high water includes Node and WASM. No shared engine changes or target releases. Shared checks 1, 2, 3 and 5 are partial (sound preference, shared edits, external playhead and recovery). Digital replay and local preview do not qualify full checks 4 or 6. No APC editor, full Crossing song, device acceptance, transport arbitration across multiple merged sources or nine-target parity claimed.
