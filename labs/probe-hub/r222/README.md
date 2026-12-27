# R222 · Bounded OLED status

[Try the real renderer](https://ai.dweomyr.it/minimidi/probe-hub/#r222) · [API](oled.h) · [Evidence](evidence.txt)

Can the main UI change selection during an update without copying a whole screen per turn or modifying recovery status? Yes. Moving the cursor changed two pages. Switching the live instrument changed three. The second view stayed byte-identical across selection, switch, Panic and a burst of edits. Both views are simulated snapshots. No player, BIOS service or physical display is required.

## Import

Use oled.h, oled.c and font.inc with pixel.h and pixel.c from /mnt/data/Firmware/R211, APC Emulator 7480455cbedfd19e9ccb270c073d218b3a5dfc24. C11, PX_VERSION 1. Plan 603a5a2, architecture 3a51b72. MIT. The font comes from Probe Hub R95 via R113 e134c7b7. R136 informs the distinction between candidate and live source. The freestanding WASM helpers in demo.c come from R211 trace.c.

```c
static oled player;
static uint8_t page_ram[OLED_BYTES];
/* Once on acquisition */
oled_init(&player, page_ram, sizeof page_ram);
/* On a status change */
oled_line(&player, 5, "LIVE DS BELLS", 13, 0);
/* One RR turn */
px_result status = oled_step(&player);
```

Check init and line returns for PX_OK. A single foreground owner serializes calls. Keep the initialized object stationary, including its embedded R211 sink. Give each view an exclusive, disjoint, readable and writable 1024-byte target. No external writes during ownership. For a shared physical display, finish or quiesce the current owner and initialize the next against actual contents. Do not mix BIOS and player writes. Neither this module nor the fixture implements physical handoff.

- Rows 0–7 hold up to 21 cells of 5×7 uppercase letters, digits, space, plus and minus. Supply a separate nonnull byte string and explicit length. Empty clears, shorter pads, inverse 1 flips the whole row. Invalid inputs leave the line unchanged. One pixel left margin, six columns per cell, one final margin. Vertical page order, top pixel bit zero.
- One step picks at most one dirty page in rotating order, renders at most 21 glyphs, compares at most 128 bytes and invokes R211 service at most once for 256 pixels. A changed page costs four calls. Unchanged bytes skip submission. PX_MORE means continue, PX_DONE completes one page, PX_IDLE means settled. Propagate other results as errors. No retries inside service.
- After the last edit from rest allow 33 calls including idle. If a transfer already started, allow up to three more calls for its immutable remainder. Edits replace desired text, including while active. Updates are incremental and mixed frames can be visible. Panic here is a status label only. No timing or physical I²C guarantee.

## Acceptance

Run `bash check.sh` from this folder on the shared Linux host. It checks the R211 manifest digest and files, then compares every native and WASM intermediate RAM image and service result over 74 calls. gold.py independently packs the same font by pixel coordinates and compares committed golden/0.page through 4.page (Piano, candidate, Bells live, Panic and recovery). GCC ASan/UBSan exercises 1023-byte refusal, guard bytes, 21 cells, invalid input, ID wrap, 100 edits in flight, reversion and isolation. Unicorn replays all five exact frames using linked Cortex-M0+ (M0 ISA model) and M33 code. No device access.

Arm GCC 12.2.1 -Os Thumb soft ABI at 0x20000000, including R211 and memset. Linked text with constants 2451 / 2007 bytes, data 0, BSS alignment 1. Per-view caller storage 404 bytes on Arm plus 1024 target, 416 plus target on native x86-64. No heap. GCC static frames for oled_step 72 / 64 bytes, plus px_service 48 / 56, write_rgb 40 / 32 and address 8 / 0. Budget separately for callers, library routines and interrupts. RR only, no PB or audio change. See evidence.txt for code hashes and individual stack reports. Repeat UI and recovery checks on integration.

In the lab checkout `bash check.sh --publish` embeds the WASM on the existing page. Run `/opt/browser-venv/bin/python browser.py http://CONTAINER_IP:8113` for muted Chromium at 360 and 1280 px. It decodes painted canvas pixels and checks all five frames, reset, burst and manual stepping against golden bytes. Verification uses the hosted origin behind the login gateway.
