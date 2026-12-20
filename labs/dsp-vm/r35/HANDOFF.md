# R35 → unified firmware review

**Use 1 KiB pages, contiguous runs and setup-only compaction.** Treat a group of closely related sounds as one allocation when they share a lifetime. Consider a 24-page pool on a busy board, 64 where the complete budget allows it. Leave voice state outside movable code. The loader can also supply the VM when a patch calls for it.

## Budget to carry forward

[Measured Arm linker spans](results/unified.csv) for the R17 Studio, both original 2 KiB slots still reserved. The image retains its resident DSP engine. The simulated card lives outside the ELF.

| Pool | Extra static SRAM | Flash span | Heap address span | Pages left with packed FM + VM |
|---|---:|---:|---:|---:|
| R17 baseline | 0 B | 1,471,872 B | 326,180 B | — |
| 16 KiB | 26,704 B | 1,476,080 B | 299,476 B | 0 |
| 24 KiB | 34,896 B | 1,475,624 B | 291,284 B | 8 |
| 64 KiB | 75,856 B | 1,475,592 B | 250,324 B | 48 |

The extra 10,320 B beyond each pool includes 9,256 B of shared VM workspace, 252 B of pool metadata and bindings, plus integration and alignment. The 368 B immutable directory accompanies the card. The linker resolves 59 fixed references to 21 firmware functions. Setup can rewrite 30 moving references. The pool starts at `0x20012800` in these three links. The standalone harness deliberately places it elsewhere.

The heap span precedes runtime allocations. In the separate R28 model (`labs/stack-boot` at `eb76f10bf6e1`, `labs/stack-boot/r28/matrix.csv`), B and C each had 40 KiB of SRAM left with short reverb. An entirely additional 24-page build would leave just 6,064 B there. Reconcile overlapping costs and inspect high-water marks before choosing a reservation. The target's planned 8 MiB PSRAM gets no credit for executable code here.

## Repeat the handoff

From `labs/dsp-vm` run `bash r35/check.sh`. R17 input `a5738652700a` supplies the R08 Studio snapshot `68a258cb8d29` with R18 edits and its R17 desk. [The overlay](overlay.py) connects the existing six-voice MIDI desk to a prebound FM2 entry. [The replay](unified.py) runs those functions from the RP2350 Arm ELF in Unicorn, with imports resolved against each actual link. It skips boot, I/O, the downstream mixer and the rest of the live system.

- **Input** at 48 kHz, one 32-frame job per step. Strike MIDI 60, 63, 66, 69, 72 and 75 at velocity 96 in jobs 0–5, send CC74 value 46 at 27, release in jobs 88–93.
- **Expected** native, interpreted and switched paths match the reference for 160 jobs. Switch jobs 12, 65 and 112, reject one invalid selection at 28. SHA256 of 5,120 little-endian signed 32-bit sums is `4ea98bb070a7c49488944bcb54452b2a7e98c1944a7ecc9844d02ca5d4e58cdd`.
- **Bindings** in mask order are native FM2, FM1, FM5 and FM32, then the matching VM entries. The standalone harness exercises every binding. The six-word Studio desk only calls FM2, native or VM. Six-operator paths require 21 words.
- **Change** only with every consumer parked and no in-flight pointer into the pool. Recalculate the dependency set, preflight missing pieces and capacity, compact deliberately when needed, then publish rebound entries. The single-owner busy flag assumes serialized calls. A real integration needs an acknowledgement from the render owner.
- **Storage** is a pinned, trusted, read-only simulation. The [builder](pack.py) validates a known set of sections and absolute relocations. Fixed imports depend on the exact firmware build. Real fallible SD reads would require staging or recovery before overwriting a working program. Integrity checks provide no privilege isolation.

## Decision for the review

Do enough setups run only native instruments to justify removing the resident VM? This experiment proves a movable execution path. It measured no saving from deleting a resident interpreter. Sharing the host workspace is a separate opportunity. Before live use, measure a parked 37 KiB move, rebind, restart and worst 32-frame job under bus traffic on a real M33. Keep the current sound running for ordinary performance edits until the separate setup window.

Offline only. No physical access, audio, cards, flash changes or hardware reservation.
