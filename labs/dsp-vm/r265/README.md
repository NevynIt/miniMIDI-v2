# R265 · Room to breathe

Import room.c and room.h alongside R250 delay.c, R230 pcm.c and R207 memory.c with R204/include and R208 numeric208.h. Use matching producer manifests in pins. The room adapts the R196 Patchbay rack delay network to a standalone R204 fw_pb. No graph, scheduler or allocation in playback.

Zero a room265 in SRAM. Call prepare265 once off the render path with an initialized R207 arena. Its 238 cleared cells occupy 15,232 bytes plus 96 bytes for the Arm descriptor. One cell short fails without consuming space. Keep this instance alive across send changes. Set decay from 0 to 30000 Q15 and mute to 0 or 1 at block boundaries. Leave pre and lines private.

Render upstream first. Assign up to two mono signed 16-bit SRAM send windows, already scaled, and a writable wet output. Null sends mean silence. Call pb265 with 32 frames at 48 kHz and zero events. Require 32 returned, zero indicates rejection. Mix dry separately. Continue scheduling with both sends closed and even while muted to preserve elapsed room time. Repreparing clears the tail.

Each block uses one saturated sum per frame, one R250 pre-delay pass (240 samples), 128 damped comb updates and 64 diffuser updates. Place code, constants, buffers and stack in SRAM per ram.ld. Arm -Os object text is 732 bytes on M0+ and 684 on M33. The 112-byte pb265 stack frame excludes callees. See evidence.txt for linked fixture sizes. Unicorn checks one primed wrap block including setup on M0 and M33 models. Access counts are neither cycles nor physical deadline measurements.

## Replay

Run bash build.sh with sibling Firmware packages under /mnt/data/Firmware or set FIRMWARE. Requires Arm GCC, host GCC, Python Unicorn 2.1.4, emcc and Node. Run node browser.cjs with Playwright and optionally supply a Labs base URL ending in slash.

Native UBSan impulse 16384 first returns 1024 at frame 1541. Last nonzero frames at feedback 0, 24576 and 30000 are 6432, 40714 and 104691. Split sends match the single impulse outside mute. Half-second energy bins are in evidence.txt. The golden stream starts with a 32-frame wrap fixture followed by six two-second renders and their per-block send, mute and absolute wet peak traces. Native and WASM match byte for byte. Browser preview attenuates and fades the final 5 ms for playback only.

[Hosted demo](https://ai.dweomyr.it/minimidi/dsp-vm/room265.html) · Choose Room only and Brief mute. Compare block 1000 with Let ring. The wet peak returns exactly. Apply this replay to both chip builds and browser before integrating a shared return.
