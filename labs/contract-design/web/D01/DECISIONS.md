# D01 · Shared memory and circular buffers

The two second reviews approved the same refinement. Final contract.hpp and examples.cpp match it byte for byte. Only documentation changed. No earlier contract dependency. The architecture baseline is 3a51b7210ce367162545fa09c0f0e715133535c8, especially firmware/architecture chapters 02 and 08. See v1/analysis.md at the draft pin for the 57-unit evidence matrix.

## Provenance

```text
D01-draft      ready    c742d54533ab58a74031e717c9111e87f3d06916
D01-planner-1  changes  a9b92c0cd5d9a85617b9569be419c141c5fc9055
D01-runtime-1  approve  2472e8b4c0abac0c5865c092d72a6544d77816d4
D01-refine     ready    22be80891589fc5e580d9a12ace36142a9969502
D01-planner-2  approve  ee0c383d6c1b725245c9488c43dd8877cd625ffb
D01-runtime-2  approve  6bc89ea7f7e7b4b058481e545b0ddf6bc3b2196d
```

Each review pair consumed the preceding proposal. Refinement consumed both first reviews and finalization consumed both second reviews. Inspect each handoff.json with git show under labs/contract-design/contracts/D01/{v1,reviews/ROLE-PASS,v2}.

## Planning and runtime

* Preserve cooperative patch order and writable past, current and future. A FIFO would discard shared history. R207's counted leases would charge local taps for synchronization they do not need. Keep checked port resolution followed by direct sample access.
* Planner pass one required complete replacement and a precise retirement deadline. Both are explicit in v2. Each source supplies valid fields or reports failure. This avoids an extra 64-byte preclear for successful PCM and any length field. One transfer per track simplifies ownership. Reject overlapping plans, including disjoint slots. Use separate staging for bulk work.
* Static geometry adds no instance fields. Reordering the five fields saved eight bytes per Cortex-M33 track. Cache each resolved port within the job. Keep typed recovery for every format. A special full-ring PCM clear lacks a demonstrated latency benefit. The linked cost of up to eight clears still needs measurement.
* R219 and R278 show why lead belongs to the endpoint plan. R275 shows why returning from a job cannot prove DMA completion. R237 and R280 require receiver-local storage and epoch checks. Never ship pointers between processors. Keep the entire baseline MCU playback path in internal SRAM including stack, literals, helpers and active samples.

## Remaining replay

V01 should compare direct windows with R207 and replay wrap, edits, failed input, delayed retirement and stale completion on desktop, WASM, Pi, mobile, RP2040 and RP2350. Validate bus contention, cancellation and ownership publication separately.

Tracks drums and Rhythm share the storage rule. Keep immutable generations through the last voice and transfer, independent of the musical cut. V08 should repeat R200 at 48 kHz and 120 BPM with A hits at 0, 3000 and 7000 repeated 12000 frames later, B held through 24000, missing flips cutting to silence, stale releases sparing replacements and independent Tracks synth chords. Preserve unrestricted polyphony. D01 demonstrates lifetime only.
