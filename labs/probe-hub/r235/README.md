# R235 · R9 SSD1306 adapter evidence · input held

[Replay on Labs](https://ai.dweomyr.it/minimidi/probe-hub/#r235). Can a selected physical panel reproduce the virtual memory view and gestures? OLED state and retained page matched. Button and encoder hardware remain unqualified.

## Import and replay

Run `bash check.sh` offline under the shared workspace. Plan 603a5a2, architecture 3a51b72. Import replay.cpp, trace.py, the three hex snapshots and golden.txt with pinned sibling R210 (93ae95b3) and R211 (7480455c). check.sh extracts only the existing R135 extension of R113 from labs/apc-emulator 73a79316. No player build. R210 native demo must match its entire golden CSV including signed quadrature ticks. The final JSON line of golden.txt contains three frames in order and four selected virtual events with separate fixture clocks. Frame data is hex, eight pages of 128 bytes, low bit uppermost. R211 converts horizontal mono into pages in 32 turns of 256 dots and rejects 257. All 1024 bytes per view match the renderer. The stopped frame returns exactly.

## What was measured

Alpha P2 A1257247063E2178 R110 rev6 mode 0, 144 MHz. Read-only SWD snapshots at live136::oled 0x2001a888 from the R110 ELF. Each hex file stores 364 bytes. First four little-endian words count frames, failures, timeouts and submissions. Offsets 20 and 24 store final submission and refresh start in microseconds. View at 28, last 128-byte page at 228. Ten stable baseline samples in capture.json. Directed console Panic then one unlock while stopped. No musical playback. Frames 81/82/83, zero faults or timeouts. Panic took 162336 µs and unlock 162316 µs to final submission, 82 writes each. Initial 78199 µs was a prior partial update. No measurement of final STOP latency or CPU cycles. Foreground polling, 2 ms submission spacing, I2C0 interrupt mask and DMA control both zero on readback. No dedicated display ISR. Reserve GP36 SDA and GP37 SCL on Alpha only, 100 kHz address 0x3c. Do not share that controller or infer equivalent pins on another board. GP14 strip and GP16/17 host isolated. No RGB/LCD qualification.

Only page 7 was retained and verified directly for each frame. Full images are reconstructions. Fresh read-only camera differences above 45 gray levels were 622, 616 and zero on return relative to baseline. No camera images stored. This does not prove each physical dot. See optical.txt. Rebuild the viewer from this checkout with python3 publish.py and run /opt/browser-venv/bin/python browser.py http://CONTAINER_IP:8113.

## Missing input and release

R9 has no documented dedicated switch or AB pair, no operator and no enumerated APC. R85 replay injected messages, R136 used Bravo and R111 measured display changes. None provides physical detents and button contacts. Resume only with confirmed pins, common reference, voltage and polarity, and an operator to press/release and turn both ways. Record timed raw levels including bounce, replay through hc_buttons and hc_quadrature and compare with virtual events. Keep button/encoder timing unqualified until then.

Inspection and transition scripts document this expired reservation only. Reused R277 inspection. No resets or flash changes. See release.txt for silent R110 stopped, host disabled, Charlie P4 R95net responsive, probe 50444668805F701C idle epoch 1017. Existing P2/P4 recovery and Delta updater untouched.
