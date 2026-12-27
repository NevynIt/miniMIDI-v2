# R249 · Afterglow

Can two sounds borrow from six common voices and release cleanly while P08 stays independent? Yes. [Play the rack](https://ai.dweomyr.it/minimidi/dsp-vm/layers249.html). At block 820 the default take has three warm voices, three bright tails and four steals. Moving Join to 700 leaves five warm voices, one bright tail and one steal.

## Import FW-P13 v1

Compile rack.c with rack.h, R204/include (1ce55d19b137) and R207 (86442b88bbe4). Optional keys.c/h binds R229 e871644d149c with R208 e559e604daeb. Use R229 synth.c for the two tables, shared across both instances. Keep the upstream notices. No changes to P08. This adapts R148/R159's merged FIFO and tail preference to a small fixed pool, with R229 oscillator, envelope and filter kernels.

Zero-initialize pb249_state. Bind up to two layer249 entries to prepared functions and distinct writable contexts for the lifetime of the rack. See take.c for two FM instances with separate 7-bit colour and cutoff. Between calls activate249 with bit 0/1 selecting layers. Invalid masks or missing bindings leave the old set intact. Removing a layer releases its voices even under pedal. Joining affects future attacks. Mask zero drains tails. To panic, reset the rack between calls and rebind. No concurrent mutation or hot unloading.

Assign output from a fresh exclusive R207 writer before each pb249 call. Publish only on return 32, discard access after publication. See test.c. A malformed block returns zero before writes. Mono Q15, 48 kHz, exactly 32 frames. Zero to four ordered note on/off or CC64 events at the block edge. Channels merged. Silent and stolen attacks consume FIFO releases. New attacks rejected conservatively above 65531 outstanding for their key.

Six slots total. At most eight allocations per block. Take a free slot, then the oldest attack in release, then oldest held. Steals cut immediately and can click. Each scan or compaction spans at most six entries. Up to six synchronous provider calls. Reset private slot on fresh even when also releasing. Add at most one signed Q15 contribution per frame to the 32-bit mix, return false after the final contribution. Never retain borrowed pointers or require cleanup on steal. FM full release takes 64 blocks. Other providers must declare their own bounds. No queue, heap, storage or UI dependency.

## Reproduce

Run bash build.sh with sibling Firmware packages (or set FIRMWARE). pins verifies all four manifests. Host UBSan covers dummy saturation, failed activation, max burst, steal, repeated pitch, pedal, mixed providers, R207 publication and 80 blocks of direct P08 equivalence. The standalone R229 test links without P13 and reproduces all 288000 samples. Golden file format per take is 48000 little-endian int16 samples then 1500 rows of four bytes (warm, bright, tails, cumulative steals). Three takes, see verify.cjs. Run node browser.cjs for muted hosted origin checks. External URL requires sign-in.

Arm GCC Thumb soft ABI -Os freestanding, no clock assumed. M0+ / M33 text in bytes is 868 / 780 rack and 332 / 316 FM, zero data/BSS. Compiled context checks give 332 B including output pointer plus 60 B per FM layer. Budget shared 1536 B tables, 64 B output, PB chain stack 240 / 232 B from static reports plus caller, input and arena. Recheck final linker map including any retained P08 code, callback closure and interrupt margin. No hardware timing or strict admission. Replay shared note, render and panic cases on adopting MCU, browser and desktop builds. Existing players unchanged.
