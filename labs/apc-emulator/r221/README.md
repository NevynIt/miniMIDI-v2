# R221 · FW-I04 · Key lights v1

Can the same immutable note snapshot drive independent physical and sounding views, pixels and APC feedback without interpreting actions? Yes, in portable software. [Try the hosted trace](https://ai.dweomyr.it/minimidi/apc-emulator/lights/). Press C4, release under Sustain, reverse the long strip, show the second layer, then lift the pedal.

## Import

From labs/apc-emulator/r221 take lights.h, lights.c, palette.inc and both notices. Compile C11 using env.sh flags and sources. Link R211 pixel.c (7480455cbedf) and R209 comm.c (d1f718a124df) once against R204 fw.h (1ce55d19b137). No action hub or player. Plan 603a5a2, architecture 3a51b72. Build checks pins and the three producer manifests under `FIRMWARE` (default /mnt/data/Firmware). R152 551788e supplied keyboard profiles, R157 1cb16dff6f65 supplied musical colours, R256 supplied feedback addressing. R09 palette adapted from NevynIt GridPico 2fa0706, Akai Key 25 mk2 protocol v1.1.

Use demo.c as the caller example only. Its scripted +12 and pedal snapshots stand in for the upstream router and voice owner. That owner resolves overlaps, sustain and release before projection. Keep buffers distinct and snapshots stable until return.

1. Fill kl_state by absolute MIDI note for physical and sounding planes. Colour 0 or strength 0 clears. Use kl_pitch or kl_drum for defaults. Optional secondary palette appears at odd caller phases. Strength 1–127 maps to seven steady levels. RGB is a nominal preview, without device calibration.
2. Initialise one kl_view per geometry with kl_linear. Override active map entries with pitches or KL_GAP. Reverse flips the entire logical order independently of serpentine wiring. kl_project validates then fills width × height active cells. Ignore unused capacity.
3. kl_pixels writes a matching caller-owned R211 view. Submit that buffer separately to the target sink. For APC instead pass an 8 × 5 image to kl_feedback with track, scene and transport masks (blink wins). Use kl_attach at connection and every reset or dropped stream. Use one feedback writer per panel. Monotonic R209 windows, retry MC_BUSY, stop on MC_EMPTY, reconnect on MC_DOWN. Success means queued, not physically delivered. Drain with mc_usb_tx. New snapshots can supersede pending states.

## Acceptance

Run `bash check.sh` (GCC/G++, Arm GCC, emsdk clang, Node). Native ASan/UBSan compares every byte of RGB strips and padded GRB matrix including odd-row reversal. Tests cover 25–88 keys both ways, gaps, invalid mappings, short output, backpressure, stale sessions, reconnect and mono blink. Native and WASM compare golden.csv columns step, physical RGB, sounding RGB, matrix RGB, packet count, pad 8 USB packet. Zero packet field means absent. Steps are press, release, reverse, alternate colour and pedal up. C4 clears on release, C5 survives until pedal up. Live replay uses `node browser.cjs http://HOST:8103/lights/` with Playwright and muted Chromium. Repeat these checks on shared desktop, web and embedded integrations when changing geometry, brightness or cable conventions.

## Limits

Control service only. Fixture clock 48 kHz, 32 frames per simulated service tick. No audio callback or voice allocation. At most 128 cells, two projection passes, one validation plus up to 128 px_put calls for pixels. Feedback checks 40 cells, scans up to 55 lamps and makes at most one mc_put_midi call with eight cable-1 events. Seven successful services repaint a stable panel with queue drainage (depth four). No heap or writable provider globals. State/view/image/adapter use 768/132/258/120 bytes on host plus link and output storage.

Arm GCC 12.2 -Os Thumb soft float freestanding M0+/M33 objects use 1716/1708 bytes text including constants, zero data/BSS. Largest individual stack frames 160/152 bytes. See replay.txt in staged handoff for hashes and external helpers. These exclude linked provider and runtime costs. No linked SRAM, inclusive stack, cycle, WCET, physical colour, transport or board qualification. No hardware or sound.
