# Starter architecture and API contract

```text
                     include/lab/gain.hpp + src/gain.cpp
                           /           |           \
native tests/example/benchmark     C ABI bridge     Pico link probe
                                        |
                                  JS buffer owner
                                        |
                                 HTML workbench
```

The C++ core is a pure, stateless, bounded block operation. Inputs are signed 16-bit samples and an integer gain where 256 means unity. Allowed gain: 0..1024; maximum block: 4096 samples. A 32-bit product is divided by 256 with truncation toward zero, then clamped to [-32768,32767]. All possible products in this contract fit signed 32 bits. These are sample-example choices, not requirements for other labs or the synth.

Status values: 0 success, 1 invalid gain, 2 null nonempty buffer, 3 block too large. Validation order is gain, length, then pointers; validation errors leave output untouched. Zero-length calls may have null pointers. The C ABI rejects negative lengths as status 3 before calling the core. Callers must provide live, sufficiently large buffers. Exact in-place operation is supported; other overlapping ranges violate the caller precondition. Native pointer lifetimes/capacities cannot be proven from raw pointers: this is not a hostile-code sandbox.

No allocations, clock reads, I/O or shared mutable state in the core. Concurrent calls need independent buffers or caller synchronization. Configuration constants are compile-time; outputs are not persistent binary packages. The bridge exports ABI version 1 and capacity, and uses an explicit int32 count/status. No host pointer is serialized.

The JS wrapper checks sample and integer ranges, allocates two temporary WASM buffers, acquires heap views after both allocations, calls the block API, copies results to JS, and frees buffers even on error. JS returns `{status, output}` for C++ outcomes; malformed JS input throws. Disposing drops the wrapper's module reference and disables further calls; engine memory is reclaimed by JavaScript GC, not a synchronous disposal guarantee. UI reset resets input controls because the example core has no state.

The browser boundary makes one processing call per block, not one per sample. These temporary allocations are acceptable for this offline workbench, not a future live render callback. The synth agent must choose its own preallocation/lifetime strategy. `tests/fixtures/gain.csv` supplies hand-reviewed known answers; native and WASM independently run the core and compare observed results. Browser smoke tests are a separate execution gate. Host timings are not RP2040 timings.
