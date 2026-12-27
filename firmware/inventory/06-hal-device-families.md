# 06 · The five HAL device families

[Inventory](README.md) · [Detailed capability catalogue](02-hal-catalogue.md) · [Shared memory and clock](../architecture/02-memory-buffers-and-clock.md)

**Current baseline, 27 December 2026.** Classify devices by the **protocol and memory representation exposed to the Engine**, not by physical connector, transport, driver, or device appearance. This is the normative high-level grouping for the five device-facing contracts. Detailed binary layouts remain to be specified. Earlier inventories and lab reports retain their implementation evidence; where they suggest a different default interface, this refinement takes precedence for the new architecture.

## One exchange mechanism

Each logical endpoint has one or more designated shared-memory buffers: input, output, or both. The Engine and HAL independently produce and consume their designated data as their jobs run. The Engine checks whether data is available; HAL publishes completed input and consumes prepared output. Neither side calls the other and waits for a response. Readiness, ownership, ordering and publication rules must be defined for each representation; this is not a request for per-sample synchronization or a blocking RPC interface.

The hardware may operate on a clock (audio, TDM, USB), without requiring synchronous calls between HAL and Engine. Hardware adapters must accommodate the real device's service deadlines. The asynchronous interface does not mean that real-time deadlines may be ignored.

```mermaid
flowchart TB
  E[Portable Engine and Native Modules]
  subgraph A[Shared memory arenas]
    M[Communication streams: MIDI windows / byte RX-TX]
    S[Audio sample rings]
    C[Normalized control values and events]
    P[Pixel surfaces]
    F[Storage requests, completions and data buffers]
  end
  E <--> M
  E <--> S
  E <--> C
  E --> P
  E <--> F
  M <--> HM[Communication adapters]
  S <--> HS[Audio I/O adapters]
  C <--> HC[Control I/O adapters]
  P --> HP[Pixel output adapters]
  F <--> HF[Storage I/O adapters]
```

## Device-facing contracts

| Family | Devices and virtual equivalents | Engine-visible shared memory |
| --- | --- | --- |
| 1. Communication Streams | USB MIDI host/device, DIN/TRS MIDI, BLE/RTP MIDI, virtual MIDI, APC feedback and keybed, MIDI keyboards/pedals; generic UART, USB CDC and selected network/virtual byte streams | Ordered MIDI message windows and generic RX/TX byte queues with distinct protocols. MIDI time implicit in the delivery window; no mandatory per-event timestamp. |
| 2. Audio I/O | ADC, DAC, I²S codecs, multiple codecs, USB Audio host/device, microphones, line/headphone/speaker paths, native OS and browser audio, test PCM sources/sinks | Circular sample buffers, baseline 32-frame PCM16 mono blocks; stereo/multichannel via channel allocations |
| 3. Control I/O | Buttons, encoders, potentiometers, analog/digital joysticks, non-MIDI pedals, mouse, computer keyboard, touchpad, gamepad, CV and gate/trigger/clock, virtual controls | Normalized values and ordered control events, including relative/absolute axes, buttons, contacts, and output values where appropriate |
| 4. Pixel Output | OLED, LCD/TFT, RGB strips, RGB matrices, simple status LEDs, optional display expansion, virtual surfaces | Pixel buffer(s) with geometry and pixel format; device-specific transfer/refresh performed by HAL |
| 5. Storage I/O | SD/microSD, USB mass storage, flash, OS filesystem/disk, browser IndexedDB and selected files, virtual stores | Asynchronous request/completion records and data buffers; read-ahead, streaming reads/writes and explicit transfers |

These are five protocol families, not five driver binaries. A single physical USB device or board may provide endpoints in several families. Shared memory may hold status and metadata in addition to the payload. Physical resource configuration remains in Board/HAL Profiles.

### MIDI: implicit time, preserve order

A MIDI message arriving in the current exchange window is delivered through that window; the basic HAL-to-Engine record does **not** require a timestamp field for every event. The same applies in the output direction. Preserve source/port identity and message order. The exact window, publication/cursor rules and behavior at boundaries remain contract work. This baseline does not promise original sub-block arrival-time precision. Musical scheduling, sequencer event positions, recordings and explicitly scheduled future windows can still use the common audio timeline. Diagnostic captures or external transport protocols may retain timestamps internally; they are not mandatory fields of the basic MIDI endpoint record. Historical timestamped lab fixtures remain valid evidence of their own formats.

APC lights are MIDI feedback: a dedicated APC driver/adapter encodes the controller-specific palette, RGB or SysEx messages and sends them via the MIDI output path. Do not treat those lamps as a framebuffer endpoint. Musical page behavior and mapping remain portable modules; only device-specific protocol handling belongs to the adapter.

Generic serial/console streams use the same shared-buffer exchange mechanism with their own byte protocol, capacity, framing and overflow/backpressure rules. A command input buffer and response output buffer are sufficient at this boundary. Lua or a diagnostic console interprets bytes above HAL; HAL does not know Lua. MIDI keeps its own message/order/timing semantics. Network transports can provide compatible streams or typed packet adapters; do not silently reinterpret arbitrary bytes as MIDI.

### Audio and controls

Audio uses the agreed shared sample windows and local frame clock; adapters handle physical format, sample-rate and packet/period differences. Controls use normalized input/output representations, so an Engine module does not need to know whether an axis came from a touchpad, joystick or ADC. Preserve meaningful distinctions such as absolute vs relative motion and press vs release. MIDI pedals or MIDI controller knobs already reporting MIDI use family 1 instead. CV and gate can be mapped to MIDI or modulation in a portable module; calibration and electrical conversion belong to the HAL.

### Pixels: one memory model

Examples of one logical surface abstraction, with different geometry and pixel encoding:

| Surface | Example width × height | Example logical format |
| --- | --- | --- |
| RGB strip with N LEDs | N × 1 | RGB |
| RGB matrix | 8 × 8 | RGB |
| OLED | 128 × 64 | 1-bit monochrome |
| Waveshare LCD HAT | 240 × 240 | RGB565 |
| Single RGB status lamp | 1 × 1 | RGB |

The profile specifies width, height, format, stride/packing and relevant geometry/ordering. The renderer writes the assigned memory surface; the adapter handles I²C/SPI/PIO signaling, wiring order, transfer completion and refresh. Browser/native simulators consume the same logical representation. No universal display hardware protocol, mandatory full-screen copy, common refresh frequency, or fixed framebuffer size is implied. The buffer may use a prepared region or tiles/windows as specified by the eventual contract.

### Storage: same asynchronous principle

A producer places a read/write/copy/stream request in shared memory and returns. HAL services it when resources permit and publishes readiness/completion. Prefetch fills the allocated destination ahead of the playhead; a writer drains prepared data. The real-time Engine consumes only the ready range. See [storage and streaming](../architecture/04-storage-and-streaming.md) for the existing prepare/ready/start model. SRAM, mapped PSRAM and readable XIP flash remain directly accessible where appropriate; a copy request is not required for every ordinary memory load. Flash erase/program is still an explicit installation/storage operation.

All synchronous HAL entry points and performance-time service steps must return within declared bounds; device completion may be later. PIO/DMA/IRQ-driven TDM, I2S and USB Audio still have physical service deadlines. The planner assigns hardware work and interrupt budgets per core; slow storage requests never block a Per Block job. The MCU Per Block baseline uses internal SRAM for all accessed code/data; stage external data before publication. See [execution and timing](../architecture/08-module-execution-and-timing.md).

## Infrastructure is not another musical endpoint

The catalogue also contains two cross-cutting infrastructure groups: **platform mechanisms** (boot, clocks, GPIO/buses, DMA/PIO, memory initialization, power, diagnostics), and **transport/deployment mechanisms** (USB/network controllers, TDM, stack discovery and SWD). They support the five families rather than multiplying the Engine-visible device protocols. TDM transports selected regions and records of any relevant family, with local copies and shared audio time; it is not a sixth media type. SWD provisions processors and is not their runtime musical data path. These group names are a navigation aid, not new frozen interfaces.

For individual devices and implementation evidence use the [full HAL catalogue](02-hal-catalogue.md). The five device contracts and the detailed infrastructure contracts still need their own ABI specifications and PC-first conformance fixtures.
