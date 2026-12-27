# 04 · Asynchronous storage, streaming and arena transfers

[Overview](README.md) · [Previous: native modules](03-native-modules-and-linking.md) · [Next: deployment](05-build-and-deployment.md) · [Streaming explorer](explorer.html#stream)

## Memory and storage are different contracts

SRAM and supported memory-mapped PSRAM are directly addressable memory. Flash is directly readable memory with a special installation/write path. An SD file, USB mass-storage object or browser file is a storage object: it can take a variable amount of time to produce bytes. Do not turn every PSRAM read into an asynchronous service operation merely to make it look like SD.

The common service contract makes storage locations interchangeable without pretending they have identical latency. `/SD/chime.wav` is a readable authoring path; the prepared plan may bind it to a storage handle, catalog entry or asset identity. Its eventual bytes can populate any compatible destination region.

```mermaid
flowchart LR
  E[Engine or native module] -->|publish request| Q[Request region in SRAM]
  Q --> S[Storage / transfer service]
  S <--> H[HAL backend: SD, flash, USB or host file]
  S -->|fill or drain| A[Allocated arena regions]
  S -->|publish completion| R[Completion and stream status region]
  R --> E
```

The HAL owns device I/O. Shared decoding, sample-format conversion and resampling logic may be implemented as portable service modules so it need not be duplicated in every HAL. From the consumer's viewpoint, the resulting stream is still an audio buffer. The implementation must account for conversion CPU/state and not hide it as free I/O.

## Requests do not imply completion

A request contains an identity, operation, source/destination descriptor, byte or frame range, and operation-specific parameters. The service publishes a completion with that identity, outcome and the range actually made available. Submission returning success means “accepted”, not “already loaded”.

Suggested semantic operations are:

| Operation | Purpose |
|---|---|
| `READ` / `WRITE` | Explicit bounded transfer between an object and memory |
| `COPY` | Explicit arena-to-arena transfer |
| `STREAM_PREPARE` | Open, describe and prime a stream without starting its playhead |
| `STREAM_START` | Apply an already prepared stream at an agreed audio frame |
| `STREAM_STOP` / `SEEK` | Stop or prepare a new source position |
| `LOAD_IMAGE_RANGE` | Populate inactive module code/state ranges according to a prepared plan |
| `FLUSH` / `CLOSE` | Complete storage lifetime, including any required persistence barrier |

Names and field encodings above are proposals, not existing commands to send to a device. A C API wrapper may publish the same request into shared memory. There is no architectural need for a synchronous C++ call into a filesystem from an audio callback.

Request/completion regions are **static shared allocations**. They are not automatically cleared by the rotating audio-ring clock. A single producer/consumer queue is a simple initial implementation. Multiple request producers can be serialized by the engine's control owner or assigned separate queues. Avoid adding a per-sample global service lock.

Callable storage APIs return within a declared bound, including queue-full BUSY or error handling. They do not wait for media or DMA. P24 (stream and prefetch) advances independently as a bounded Round Robin or reserved mandatory service job. Account for worst supported service interval, deferred turns, storage stalls and sustained bandwidth when sizing ready windows; reject configurations whose required lead cannot be supported. No assumption that a completed request is immediately usable before the publication rule. See [timing contracts](08-module-execution-and-timing.md).

## Streaming example: a WAV into track 5

The desired request is conceptually:

```yaml
operation: STREAM_PREPARE
source: /SD/chime.wav
source_frame: 24000
destination_track: 5
channel_layout: mono_pcm16
ring_blocks: 16
conversion:
  source_step: 2
  filter: explicit_profile
```

Use a frame offset after decoding the container layout, not an unexplained byte offset into a WAV file. The plan must also define output rate, channel selection/mixing, sample format, looping and end behavior. “Every second sample” and “average pairs” are different transformations. A simple pair average is not a generally sufficient anti-aliasing filter for arbitrary downsampling; choose and document the intended conversion or deliberately accept its sound.

The logical protocol separates four positions:

| Position | Meaning |
|---|---|
| Source position | Where content is read from the sample/file, potentially fractional for resampling |
| Write/prefetch position | Through which output frames data has actually been produced |
| Read/playhead position | Which prepared content frame will be consumed next |
| Audio clock position | When that content must appear in the system timeline |

A ring allocation alone does not define the relationship between these positions. A streaming FIFO's “available samples” is not automatically the same as a live TDM track's history/current/future partition. The adapter binds source progression to future audio windows only when the stream is started.

## Prepare, ready, arm, play

```mermaid
stateDiagram-v2
  [*] --> Idle
  Idle --> Preparing: prepare request
  Preparing --> Ready: required initial range available
  Preparing --> Failed: source or transfer failure
  Ready --> Armed: start at frame K
  Armed --> Playing: audio clock reaches K
  Playing --> Preparing: stopped seek and re-prime
  Playing --> Draining: stop a recorder
  Playing --> Idle: stop playback
  Draining --> Idle: final writes and requested sync complete
  Playing --> Failed: configured starvation/error outcome
  Failed --> Idle: explicit cleanup
```

Before `K`, the first source sample remains the first sample: time spent reading SD must not silently advance the musical playhead. After start, the renderer consumes prepared samples according to the agreed clock mapping. Refills proceed ahead of it. “Ready” describes a defined initial buffered range, not a promise that every future read will meet its deadline.

For a precise scheduled start, either prepare sufficiently early and arm only after readiness, or define the missed-start behavior explicitly. Starting whenever SD happens to finish gives nondeterministic onset. No infinite retry or busy wait is inserted into the render path.

The completion owner publishes only fully prepared data. Track identity, request generation and destination lifetime prevent a late completion from writing into a region already reassigned to another performance. This can be handled in the service/control path, rather than adding checks to every DSP read.

## Buffer depth and storage stalls

At 48 kHz, 16 blocks of 32 frames hold only **10.667 ms** per channel if all blocks are used for read-ahead. A retained-history window or reserved future space leaves less usable prefetch. A 32 ms stall can therefore exhaust it even when average storage bandwidth is high.

The [R138 storage experiment](sources.md#r-storage) reported long reads above 30 ms and different outcomes for 4 KiB and 16 KiB prefetched stereo data. It used a particular RP2040 board/card and a particular PCM24 workload, not this new PCM16 contract. Use those observations to justify measurement and margin, not as a universal bound for every SD card.

A rough capacity condition for one stream is:

`usable_ready_frames >= output_rate * covered_stall_seconds`

This ignores competing streams, conversion work, storage overhead, the next refill and safety margin. Sustained service bandwidth must also exceed sustained consumption. Buffering hides a bounded gap; it cannot repair a permanent bandwidth deficit or guarantee survival of an unbounded device stall.

The selected policy requires SRAM working windows for all baseline MCU Per Block access; optional larger PSRAM prefetch and full preload for unpredictable/random-access content are preparation choices. Keep the memory costs visible in the offline plan. Do not create an invisible second cache budget inside every service.

## Output streaming and recording

Recording reverses the direction. Audio jobs write completed blocks into an agreed region; the storage worker drains them. A completed transfer can free the consumed buffer, but it does not necessarily mean the file is durable on the medium. `FLUSH/CLOSE` semantics must state when required persistence work is complete.

The performer cannot block waiting for a slow card. The prepared recording policy therefore chooses an outcome when the producer outruns storage: stop/abort the take, drop defined blocks with gaps recorded, or use enough separately budgeted staging for the expected workload. The design does not silently prescribe one artistic policy for all recorders.

Published old takes remain separate from an unfinished candidate. Catalog replacement or file finalization belongs outside the sample loop. Previous [tape and storage labs](sources.md#r-sequencer) provide useful queue/drain and undo experiments, but their callbacks are not already the final asynchronous protocol.

## Native image loading uses the same transport, not the same activation semantics

A loader can request bytes from SD, flash or the browser using the same service machinery. The destination is an inactive native range selected by a prepared plan. After transfer, the runtime zeroes BSS, binds the RAM context, performs required platform cache/publication work and calls explicit lifecycle entries.

A `READY` byte range is not yet a running module. Activation occurs only when all required ranges and providers are ready and the affected processor is in its configuration state. Never overwrite instructions or state still in use by that processor. The final architecture does not require hot code swapping during a performance.

## Transfers among SRAM, PSRAM and flash

| Transfer | Intended use | Important distinction |
|---|---|---|
| Flash → SRAM | Small hot wavetable or native direct image | Plan and finish before use; flash reads can contend with XIP code |
| Flash → PSRAM | Larger sample bank or working set | Volatile destination; RAM bindings differ from installed flash addresses |
| PSRAM → SRAM | Explicit read-ahead window | Required before baseline Per Block consumption; other qualified entries may access PSRAM directly |
| SRAM → PSRAM | Long recording/history or prepared output | Publish completion before another core/device uses the range |
| SRAM/PSRAM → flash | Installation, saved content | Erase/program operation, not a normal memcpy |
| File → arena | Stream or preload | I/O latency and source-format handling remain explicit |

A transfer service may use DMA, CPU copies or a platform-specific engine. It must handle cache visibility, alignment and overlapping-copy semantics where permitted. An asynchronous copy gives the renderer predictably fast SRAM access only **after** it has completed; it does not make the source faster.

## Resampling, seek and loops

A half-speed/double-speed sample cursor may need interpolation or filtering state across blocks. A seek must define whether that state resets or is primed from earlier samples. Looping must define end-point handling, the read-ahead wrap and behavior at file end. Keep these semantics in the portable stream/conversion contract so browser and hardware rehearse the same musical behavior.

For wavetable synthesis, arbitrary phase lookup and fast changing pitch can defeat sequential streaming. Bind the table directly or preload the needed wave/bank; do not assume one ordinary audio-stream request supports every oscillator access pattern.

## Latency policy without a sandbox

The baseline requires no instruction quotas, per-sample bounds validation or automatic rescue of faulty native code. It does require the application to know whether a stream is ready and whether a recording completed. Queue bookkeeping, publication ordering and a defined underrun behavior are functional parts of I/O, not protective virtualization.

What remains to specify is the compact descriptor layout, queue ownership across cores, completion generation rules, state transitions and supported conversion profiles. The explorer is a deliberately simplified FIFO model for understanding read-ahead; it is not the final service implementation or a measured SD model.
