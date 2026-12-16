# Gain example reference

This is build/binding scaffolding, not a prescribed synth design. The sample was written for the starter; it does not recover or validate legacy miniMIDI algorithms.

```text
C++ gain -> native example/tests
        -> C ABI -> WASM -> browser UI
        -> optional Pico link probe
```

`apply_gain` processes caller-owned signed 16-bit samples. Gain is Q8 (256 = unity), allowed range 0..1024; maximum block is 4096 samples. It multiplies in 32 bits, divides by 256 toward zero and saturates to int16. Status: 0 success, 1 invalid gain, 2 null nonempty buffer, 3 excessive length. Validation failures do not write output. Exact in-place operation is supported; other overlaps are outside the contract. The caller supplies live buffers of sufficient size.

The JS wrapper allocates temporary WASM buffers, calls C++ once per block, copies the result and frees them. Views are acquired after allocation to account for memory growth. These allocations suit offline inspection, not a live audio callback. Disposal disables the wrapper; module memory reclamation is GC-managed.

The core has no allocation, I/O or shared mutable state. Pico code size, stack use and timing are unmeasured. PC/browser behavior cannot establish physical audio/DMA performance. Replace this example and its notes with the experiment's own architecture as it develops.
