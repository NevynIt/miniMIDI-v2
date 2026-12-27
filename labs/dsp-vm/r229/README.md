# R229 · Six keys

Can a standalone fixed-point synth fill one R207 window under a full event burst? Yes in functional replay. No clock or deadline qualification.

## Import for P09, P10, P12, P13 and G01

Compile synth.c with synth.h and pitch.inc, include R204/include (1ce55d19b137), R207 (86442b88bbe4) and R208 (e559e604daeb, including wave.inc). See pins for exact verified package manifests. Based on R16 envelope, R159 FM and filter and R208 Atlas table. See lab NOTICE.md. Pitch increments are rounded 2^32 × 440 × 2^((key−69)/12) / 48000.

Call p229_init once per instance with immutable wave and pitch arrays. Each call assign output to a fresh exclusive mono mm_output lease, run p229_pb and publish only on 32. See test.c. Rejection returns zero before writes. Do not retain access after publish. No rack, storage, UI, callbacks or allocation. Host take.c and fixture.c are test clients only.

* 48 kHz, exactly 32 signed Q15 samples. Zero through four ordered note on/off or CC messages applied at window start, channels merged. CC74 colour, CC71 pole, CC64 sustain. Unmapped CC ignored. No internal queue. Panic clears notes and sustain.
* Six voices. Prefer free then oldest releasing then oldest held. Repeated notes release FIFO including stolen attacks. Conservative rejection above 65531 outstanding attacks on a key before a new attack window. Full attack 64 samples, release up to 2048. At most 192 voice visits and 384 lookups per window, six expiry scans of six and four events each scanning six twice. Panic clears 128 counters outside PB.
* Arm GCC 12.2.1 Thumb soft ABI -Os freestanding. M0+ / M33 text 1064 / 1012 B, tables 1536 B, zero data/BSS or undefined imports. Local state 380 B plus three 32-bit pointers, exclusive 64 B window and 64 B PB stack including zero-stack lookup. For SRAM residency include text, tables, context, stack, input block/events and caller arena/leases. Recheck final map, ABI and caller stack on integration. No physical timing inferred.

## Replay

Run bash build.sh with /mnt/data/Firmware packages or set FIRMWARE. Host UBSan, two Arm fixture compilations, exact native versus standalone WASM match over six rolled chords and golden.sha256 for concatenated little-endian PCM. test.c checks full and rejected bursts, lease, FIFO, pedal, steal, note extremes, phase wrap, filter rails and silent tails. Replay shared note, render and panic checks on desktop, browser and MCU before adoption. No existing player changed.

[Live demo](https://ai.dweomyr.it/minimidi/dsp-vm/keys229.html) uses the same PB and traces. Run node browser.cjs against the live Labs origin with muted Playwright. External sign-in required.
