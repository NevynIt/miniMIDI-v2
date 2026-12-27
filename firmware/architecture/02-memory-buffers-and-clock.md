# 02 · Memory arenas, shared buffers and audio time

[Overview](README.md) · [Previous: system](01-system-and-targets.md) · [Next: modules and linking](03-native-modules-and-linking.md) · [Interactive explorer](explorer.html#memory)

## Four logical allocations, not four mandatory memories

| Region | Purpose | Normal access | Lifetime |
|---|---|---|---|
| SRAM Shared Arena | I/O blocks, modulation, MIDI, requests, small shared state | Native reads/writes; DMA where appropriate | Prepared performance; some persistent regions may survive a plan change by explicit choice |
| PSRAM Extended Arena | Long delay lines, samples, loopers, large tables, prefetch | Direct memory access on supported hardware; optional staged transfers | Until reset/reconfiguration; volatile |
| Flash Asset Arena | Immutable waveforms, sample data, presets and prepared assets | Direct XIP reads; explicit installation operations for writes | Installed catalog generation |
| Native Module pool | Code, local constants and private state for loaded modules | Per Block code in internal SRAM; other qualified entries may use PSRAM; XIP code has a distinct installed reservation | Active performance |

These are logical ownership/placement regions. A flash chip can contain bootstrap, catalog, assets, saved plans and context-linked XIP code. Those reservations must not overlap. The flash asset arena does not make flash writable by ordinary CPU stores. The native pool does not create extra RAM beyond the physical budget.

Capacities and base addresses come from a **Memory Profile** chosen for the firmware and deployment. Earlier 64 KiB shared RAM, 16 KiB native code and 8 MiB PSRAM values were examples, not mandatory limits. A compute-only RP2350 can dedicate substantially more SRAM to buffers and modules than a USB/UI-heavy base, subject to all actual reservations.

A complete budget includes kernel/HAL code in RAM, module code, `.data`, `.bss`, per-instance state, stacks, queues, DMA buffers, alignment gaps, any heap, scratch and caches. Do not count the same buffer twice under both “module state” and “shared arena”. Do not treat 520 KiB as one universally free 520 KiB linker range. [Hardware maps](sources.md#h-rp2350) and the linker must account for the actual banks and reserved regions.

## Element size and addressing

The baseline data unit is **64 bytes**. An audio interpretation is 32 signed PCM16 samples for one channel. At 48 kHz it represents 32/48000 seconds, or approximately 666.667 microseconds. A stereo block uses two such channel blocks, not one. MIDI and control records use the same storage granularity but their own formats and counts.

For a static PCM16 block:

```cpp
// Illustrative arithmetic; profile validation occurs before performance.
uintptr_t address = arena_base + (uintptr_t(block_id) << 6)
                              + (uintptr_t(sample_index) << 1);
```

The shift by six follows from the fixed block size, not from a fixed arena size. A 64 KiB arena has 1,024 blocks; a 256 KiB arena has 4,096; an 8 MiB arena has 131,072. Use an identifier representation large enough for the largest supported bank. Do not retain the earlier “10 bits for buffer ID” as a global ABI restriction.

Addition may be expressed as bitwise OR only when base alignment and disjoint offset bits make the two equivalent. Power-of-two allocation alone does not establish that condition. Normally, let the offline linker bind the final pointer instead of requiring a module to reconstruct a bank address per sample.

A logical reference is an arena/region identity plus an offset or named resource. It is not necessarily a raw address in a saved file. Resolve it to local pointers or direct-link symbols during preparation. This preserves reuse across target memory profiles and across Linux/WASM address spaces.

## Static regions and circular tracks

A static region is useful for wavetable data, parameters, registers, pixel surfaces or a command queue. It does not rotate because an audio clock advanced. A circular track represents a moving window of audio or ordered MIDI events. Both use the same underlying allocation infrastructure, but their semantics are deliberately different.

**MIDI endpoint refinement:** the basic HAL-to-Engine and Engine-to-HAL MIDI messages do not require individual timestamps. Time is implicit in the shared delivery window/cycle, and messages preserve order. Sequencer scheduling, recorded musical positions and explicitly scheduled future windows may still use the common timeline. Historical timestamped fixtures and external transport details are not normative endpoint fields. See [the five HAL families](../inventory/06-hal-device-families.md).

The existing design already supports rings larger than two blocks and writable past, present and future. [Track-window ADR](sources.md#r-rings), [writable-ring ADR](sources.md#r-writable-rings) and [the v1 implementation](sources.md#r-original) are the basis. We are retaining that model, not replacing it with a conventional ping-pong buffer.

```mermaid
flowchart LR
  P[Retained history] --> C[Current interval]
  C --> F[Prepared future intervals]
  F --> R[Oldest physical slot recycled into the far future]
  R --> P
```

For a track of `N` blocks, `F` future blocks and one current block, the retained past contains `N - F - 1` blocks. `N` is a power of two for masked wraparound. It is the **region's** capacity that determines wrap; an address must not wrap into an adjacent track.

With block number `t`, relative block offset `d` and within-block sample `s`:

```cpp
// N must be a power of two. Signed offsets must be converted deliberately.
uint32_t slot = (uint32_t(t) + uint32_t(d)) & (N - 1);
uint32_t cell = (slot << 5) + s;
int16_t* p = track_base + cell;
```

A module may instead bind an offset window or use a sample-granular circular mask. The formula is an example of a clock-indexed track, not a rule that every sampler read head must equal global time.

### What moves when time advances?

The samples do not move. The interpretation of the slots moves. For one advance from `t` to `t + 1`, recycle the slot that now represents `t + 1 + F`. Clear only that newly admitted far-future interval. Clearing the new current interval would erase material intentionally prepared ahead of time.

Example: with 16 blocks and three future blocks, a click written at `t + 3` becomes current after three advances and remains in history afterwards. It is not destroyed merely because the write became current. In a long stall, advance by the actual elapsed intervals; a whole missed ring turn retires all prior contents. A running processing call uses one stable time reference even if hardware advances meanwhile.

[The explorer](explorer.html#ring) shows fixed physical cells, their changing time labels, and a prepared marker surviving the current boundary.

### Shared writes and read visibility

An ordinary write replaces a value. Accumulation is explicit. Several processors in a local schedule may deliberately read and overwrite the same track history. A later reader sees earlier edits; a consumer that already copied the samples retains its earlier copy. A branch in the Patchbay does not inherently create a private snapshot.

The scheduling model is cooperative and defined, without forcing a global lock/barrier at every interval. This is the intended behavior in [local execution order](sources.md#r-order) and [cooperative playback](sources.md#r-cooperative). Across CPU cores or DMA, a valid ownership/publication convention is still necessary. “No sandbox” does not make a C++ data race well-defined or make DMA cache-coherent by wishful thinking.

Keep synchronization at handoff/block boundaries where possible: publish completed regions, use stable references and retire work before reuse. No mandatory bounds checks, reader locks or descriptor lookup per sample are introduced by this architecture.

For mutable connections, the Patchbay library prepares a coherent RAM binding revision and the Engine publishes it at the appropriate block boundary. Each Per Block job resolves input/output views once, then performs ordinary native linear accesses. Multiple readers can share a valid region with independent views; multiple writers require explicit merge/mix or ownership. Fixed immutable references remain eligible for direct linking. Publication and buffer lifetime must be defined across cores and DMA.

## Time: one audio timeline per processor

The local clock counts **audio frames**. Where TDM provides timing, count shared frame-sync pulses and establish a common start epoch. Every processor then assigns the same frame number to the same pulse. One baseline block consists of 32 frames; `block = frame >> 5` and `within_block = frame & 31`.

Musical time is different. A sequencer changes tempo, loops or seeks without making the audio frame clock rewind. USB's packet cadence is also different and belongs in the adapter. A USB packet can span several processing blocks or part of one. [TDM clock ADR](sources.md#r-clock) explains the inherited separation.

```mermaid
flowchart LR
  T[TDM frame sync, or local HAL clock] --> C[Audio frame counter and epoch]
  C --> B[32-frame processing windows]
  B --> J[Prepared local job order]
  C --> M[Event windows and scheduled musical time]
  M --> Q[Sequencer musical clock]
  B --> I[USB / I2S / TDM adapter boundaries]
```

The hardware interval in flight is not necessarily a complete input or a writable output. Receive DMA may still be writing current input; transmit DMA may already have fetched current output. Plans select completed input and future output windows with enough lead. Do not impose one universal `-1/+1` lead: the old labs include different tested schedules. [Wire-slot ADR](sources.md#r-wire-slots) distinguishes clock identity from pipeline latency.

Processing order is known and intentional, not a demand for a formal whole-system determinism proof. For a state cell updated once per block, a later module sees its latest value. For a parameter that must vary within the block, use an audio-rate modulation stream or timed events. One final scalar cannot represent a history of 32 parameter values.

## TDM and distributed modulation

Each processor owns its own SRAM/PSRAM. TDM replicates selected content into receiver-local regions. The transmitted identity is a channel/region plus timeline position, not a source CPU pointer. Receive placement preserves the original intended interval rather than labelling data by when a service routine happened to finish.

```mermaid
sequenceDiagram
  participant P as Modulation producer
  participant T as TDM transport
  participant A as Synth on processor A
  participant B as Synth on processor B
  P->>T: Parameter bank or modulation block for frame K
  T->>A: Stage local copy for K
  T->>B: Stage local copy for K
  Note over A,B: At the common frame K, consume the prepared data
```

A multiword parameter bank should be published as a complete bank/version at its effective frame, not half old and half new values. The local consumer on the producer processor needs the same effective-frame policy as remote consumers. Clock agreement is necessary but does not by itself guarantee simultaneous modulation.

Audio, MIDI, control data and modulation all fit the abstraction, but **wire capacity and encoding still matter**. A 64-byte-per-block mono payload at 48 kHz costs 96,000 payload bytes/s; protocol overhead consumes additional capacity. Slow-changing parameter banks need not consume a dedicated full audio-rate stream. The exact wire mapping remains a HAL/transport implementation choice.

## PSRAM: ordinary addressable memory with different costs

On RP2350, appropriately configured QMI PSRAM is memory-mapped and accessible by ordinary code. The hardware supports instruction fetch through XIP as well as data access; permission/configuration and memory-device compatibility still apply. The HAL initializes it, but a request/copy through SRAM is **not mandatory for every access**. [RP2350 memory system](sources.md#h-rp2350), [SDK APIs](sources.md#h-sdk).

The selected policy retains direct access for qualified non-Per-Block work, plus explicit asynchronous prefetch/copy. The initial MCU Per Block baseline requires internal SRAM for the complete accessed code/data path, including stack, state, tables, samples and history windows. PSRAM is a natural home for long histories, sample banks and bulk preparation data; a planned SRAM working window or full preload is required before Per Block use. A random-access algorithm that cannot satisfy this must be changed, omitted or separately qualified in a future profile. See [execution and timing](08-module-execution-and-timing.md).

Flash and PSRAM share external-interface/cache resources on a typical RP2350 QMI arrangement. Cache misses, transaction sizes and concurrent CPU/DMA traffic make latency variable. DMA transfers are not free: they consume bus capacity and can affect execution. Cache maintenance and cached/uncached aliases are HAL concerns; mixing aliases without a defined publication rule can give stale data. No single bandwidth figure is a worst-case latency guarantee.

Simple capacity calculations for PCM16 at 48 kHz:

| Allocation | Mono capacity | Stereo capacity |
|---|---:|---:|
| 16 × 64-byte blocks per channel | 10.667 ms | 10.667 ms, requiring two channel regions |
| 64 KiB total audio memory | 0.683 s | 0.341 s |
| 8 MiB total audio memory | 87.381 s | 43.691 s |

These use the entire allocation for samples. Ring history/future reservations, metadata and other users reduce usable content time. A stereo looper doing one full-rate PCM16 read and write moves 384,000 payload bytes/s before bus overhead.

## Flash as an asset arena

Flash assets are shared immutable data during performance. Wavetables, sample arrays, precomputed functions and presets can be bound directly by qualified non-Per-Block work or explicitly copied into SRAM/PSRAM. All data read by baseline MCU Per Block jobs must already be in SRAM. A sample is not automatically an oscillator wavetable: rate, channel layout, length, loop points, interpolation and intended access pattern remain metadata.

Large streaming samples can benefit from windowed prefetch. A periodically traversed or randomly accessed wavetable may be better copied entirely; a sequential prefetch window cannot guarantee arbitrary phase jumps. Shared copies may be reused by several synths as long as their lifetime and format agree.

The 64-byte logical block is **not** a flash erase sector or programming page. Installation respects actual flash geometry and the SDK's XIP restrictions. Erasing or programming while the other core, interrupt handlers or DMA still access that flash is not ordinary performance operation. [Flash programming guidance](sources.md#h-flash).

## Memory properties belong in the plan

The planner needs each region's size, alignment, addressability, mutability, executable capability, required initialization and expected access class. Read-only flash, writable PSRAM and SRAM are not interchangeable just because all have pointers. A package can state a requirement such as “writable memory” or “hot internal SRAM”; an advisory preference can allow alternatives.

The final plan pins direct-linked resources for the performance lifetime. Shared RAM bindings for context-linked modules may be prepared at load time. Neither model requires the module package to know the total number of arena blocks. Missing resources fail preparation rather than silently shrinking a delay or changing a waveform.
