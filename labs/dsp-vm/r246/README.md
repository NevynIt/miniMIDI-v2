# R246 · Vowel bloom

[Play the profiles](https://ai.dweomyr.it/minimidi/dsp-vm/partials246.html). Does the resonance stay put while pitch moves? Open peaks at harmonic two for 375 Hz and harmonic four for 187.5 Hz. Both produce the same 750 Hz peak. Browser bars measure the solo PCM using an 8192-sample Hann window. The later chord shows the total number of active partials.

## FW-P10 v1 import

Compile additive.c with additive.h, R204/include (1ce55d19b137), R207 (86442b88bbe4), R208 (e559e604daeb), R229 (e871644d149c). See pins for exact staged hashes. Reuse R229 synth.c with section GC for shared pitch and wave tables. Original harmonic and formant profiles implement the retired synth-engine research direction. Uses R245 slot and trace conventions, R229 envelope and R208 lookup. No rack, VM, spectral analysis or heap in the render path.

Zero additive246 and bind prepared SRAM tables, profile 0–2, partials 1–8 and a fresh exclusive mono Q15 output each call. Call pb246 at 48 kHz with 32 frames. Publish on 32. Invalid inputs return zero before mutation. See fixture.c and take.c. Supply 0–4 ordered note messages. Channels 1–4 directly address slots. Reattack restarts phase. Matching Off or On zero starts release. Reset between windows for Panic. Changing profile or cap between blocks preserves phase but can click.

Harmonics use multiples of one wrapping phase per slot. Harmonic gain starts at 8192 Q15 and halves at each harmonic. Open adds triangular peaks centred at 750 and 1875 Hz. Round uses 375 and 1125 Hz. Half-width 375 Hz, peak additions 8192 and 4096 over a fundamental floor of 3072 and upper floor of 256. Stylized resonances only. Frequencies at or above Nyquist are excluded. Dense low notes may saturate. No independent detuning. At most 32 gain calculations and 1024 interpolated partial samples per call.

## Acceptance and estimate

Run bash build.sh with sibling Firmware packages, Arm GNU, emsdk, Node and Python Unicorn 2.1.4 (local R132 fallback). Host UBSan checks rejection, Nyquist, full chord, phase wrap and release. trace.py compares six 256-sample steady-state spectra against analytical amplitudes within two Q15 units and checks every off-harmonic bin. Largest residual 0.168. golden.sha256 pins these PCM16 vectors plus three takes. Each take includes 64 simultaneous-attack samples, 48000 solo-to-chord samples and 1500 rows of four uint32 values (first phase, envelope, total partials, voices), little endian. Node compares all three musical takes with WASM. Run node browser.cjs for muted checks against the hosted origin. External sign-in required.

Thumb -Os soft ABI, object data/BSS zero, no unresolved imports. Shared tables 1536 B, instance 144 B including four 32 B voices, output 64 B. Add input, caller and interrupt margin. Unicorn replays two SRAM blocks per algorithm on M0 and M33 models and checks PCM, phase and envelope. Staged out/*.pc.gz holds ordered little-endian uint32 PCs with corresponding disassembly.

| Target and assumed clock | Text | Stack | Peak observed instruction callbacks | At 1 cycle each | At 2 cycles each |
|---|---:|---:|---:|---:|---:|
| M0+ at 125 MHz | 942 B | 80 B | 67038 | 536 µs | 1073 µs |
| M33 at 150 MHz | 848 B | 64 B | 36938 | 246 µs | 493 µs |

These illustrative throughput scenarios span a 667 µs deadline on M0+. Four slots are a structural limit. Callbacks do not measure cycles, memory stalls, bus contention or worst-case paths. No hardware qualification. Recheck final placement, scheduling and note, audio and panic replay before adoption on MCU, desktop and browser. Existing players unchanged.
