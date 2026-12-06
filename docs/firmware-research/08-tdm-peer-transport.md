# TDM for audio and messages between boards

The Base supplies BCLK and frame sync and assigns transmit slots during commissioning. In operation, CPU boards send audio and typed messages on the shared `MCU_D0…D3` lines. Each board can queue a message at any time and transmits at its next assigned opportunity. Every connected receiver can observe a physical transmission. The destination in the packet selects which endpoint acts on it. I²C remains available for setup, Button Banks, OLEDs and codec registers.

## Physical bus and frame

| Item | Proposed starting configuration |
| --- | --- |
| Clocks | 48 kHz frame sync × 256 clocks = **12.288 MHz BCLK**. Eight 32-bit words per lane per frame. One frame lasts **20.83 µs**. |
| CPU board lanes | `MCU_D0…D3` are shared across bays and faces. A slot lease is `(lane, slot range, owner, epoch)`. A board may write multiple slots. Different lanes can carry different writers at the same time. |
| Word format | Bits 31–16 carry signed PCM16. Bits 15–0 carry one message-stream word. One writer owns both halves. Start with a low half of zero when the scheduled stream is idle. Receivers ignore unassigned slots and guard windows. |
| Audio board | The existing codec uses `CODEC_RX`/`CODEC_TX` with the same clocks. Keep its serial framing and ADC DOUT arming separate from the MCU word format. A 16-bit stereo codec can expect adjacent samples in its DSP mode. A codec offset must come from its own frame map. |

The [Base connector](../../hardware/base/interface/connector_pinout.csv) ties the four MCU data nets across all bays. The [Processing stack schematic](../../hardware/processing/03_Stack_discovery_and_service.kicad_sch) connects those shared nets to MCU I/O through series resistors. Such resistors do not arbitrate between push-pull outputs. The [TI codec timing](https://www.ti.com/lit/ds/symlink/tlv320aic3101.pdf#page=21) documents offset and high-impedance DOUT behavior. [Raspberry Pi’s PIO SDK](https://datasheets.raspberrypi.org/pico/raspberry-pi-pico-c-sdk.pdf) documents pin-direction control; it is a mechanism to test on the RP2350 bus.

### One frame, four lanes

[Explore the frame and guarded-lane example](../firmware-atlas.html#tdm).

| CPU lane | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| D0 | Base | Base | — | — | — | — | — | — |
| D1 | Processing | Processing | — | — | — | — | — | — |
| D2 | TRS MIDI | TRS MIDI | TRS MIDI | — | — | — | — | — |
| D3 | — | — | — | — | — | — | — | — |

This example gives Base and Processing two words and the TRS MIDI board three words per frame. Base and Processing can send stereo samples and message words concurrently. The TRS MIDI board uses message words and leaves its PCM halves idle. The schedule can give any board additional eligible slots. Unused slots have no transmitter and their sampled value is discarded.

**When more writers are needed on one lane**, a candidate D1 frame uses `[Processing 1 L, Processing 1 R, guard, Processing 2 L, Processing 2 R, guard, idle, idle]`. A guard word lasts 2.60 µs at this clock and is a conservative initial test setting, not a measured electrical requirement. Include handoff across the frame wrap. Only shrink the guard after measuring output-enable, data setup/hold and loaded signal integrity. Every lane/slot must have exactly the assigned writer or be high impedance.

## Options for using the low 16 bits

| Option | Capacity and cost | Use |
| --- | --- | --- |
| **PCM16 + message word on owned slots** | Retains eight logical PCM tracks per lane at most and gives the same number of 16-bit auxiliary words. Audio and control have the same physical writer. | **Start here.** Test stereo audio and messages at the same time without changing the existing clocks. |
| **Two PCM16 tracks per word** | Up to sixteen logical tracks per lane, with both samples owned by one transmitter. A profile still needs independent message slots or a message lane. | An audio-heavy profile can switch selected slots to PCM pairs after measuring track demand. |
| **Some slots or one lane for messages alone** | Full 32-bit payload where selected and simpler accounting. Sacrifices PCM capacity in those locations. | Use if the TRS MIDI board, clocks or bursts need more channel capacity. |
| **Multiple writers per lane** | Increases node count or placement flexibility. Turnaround and guard slots reduce usable capacity. | Qualify after the exclusive-writer test. A known slot lease is required even if a node has nothing to send. |

At 48 kHz, one low word per frame gives **96 kB/s** of auxiliary capacity before packet overhead. Two give **192 kB/s**. Four fully allocated CPU lanes provide an ideal maximum of 32 PCM16 channels plus 32 auxiliary words per frame, or **24.576 Mbit/s** of auxiliary bits. Guard slots, reservations and I/O/DMA allocations reduce that maximum. Capturing all four lanes consumes up to **6.144 MB/s** of 32-bit lane-word data before any extra copies. Measure the actual SRAM/DMA path before sizing buffers.

## Ordering and addressing

```mermaid
flowchart LR
  app["MIDI, route or synth endpoint"] --> enc["TDM Packets on source board"]
  enc --> phy["Source TDM I/O and assigned slots"]
  phy --> bus["Shared MCU_D lanes"]
  bus --> owner["Addressed owner validates and acts"]
  bus --> other["Other nodes can observe"]
  owner --> reply["Owner uses its own slots for the result"]
```

1. **Commission.** The Base identifies a module by physical branch/height and descriptor. Assign a short Node ID, generation and an approved writer/sample map. A plausible first implementation stages a record over the selected I²C branch and reads back its schedule hash while the node stays silent. The Processing schematic exposes the local MCU and EEPROM on the selected mux channel. Qualify the TRS MIDI commissioning path on the prototype. I²C setup ends before runtime data traffic begins.
2. **Synchronize and arm.** Receivers first listen with TX off. The Base sends a TDM sync message with an epoch and a frame reference tied to a known transmitted frame. Each follower verifies its schedule hash, frame length and alignment before an explicit future-frame arm. A lease is valid only for the current epoch and while synchronized. A reset board stays silent until armed. Slot reassignment starts at a quiescent epoch boundary after the old owner is known quiet.
3. **Order within a source stream.** One baseline stream per sender. Its low words are consumed in increasing frame order and, inside a frame, in its configured slot order. Serialize one packet at a time per stream. If a board has capacity on multiple lanes, begin with separate streams and explicit sequence numbers for each. Avoid striping one packet across lanes until validation shows a need. For simultaneous scheduled events use frame/within-frame order and a stable tie breaker such as source and sequence; independent parameter edits are serialized by their owner.
4. **Address the owning interface.** A packet names a source node, destination node and registered kind. Payloads use typed targets such as `RouteAddr{node, route}`, `SynthAddr{node, synth}`, `EffectAddr{node, effect}` and `EndpointAddr{node, port}`. Every receiver sees the traffic. A Set operation is accepted only at its matching owner, with valid IDs and revision. Reserve an all-nodes destination for defined sync or status operations.
5. **Observe faults independently of the serial loop.** A receiver rejects a stale epoch, unscheduled source, invalid length or failed CRC. Timestamped MIDI includes a deadline, stream identity and generation. Reserve capacity for note releases and clock/status; report overflow and release affected voices if continuity is lost. Set operations return an intent-correlated result and may retry idempotently. Loss of clock, underrun or lease expiry must make TX safe even if a PIO state machine is waiting on a missing clock edge. Prove an independent release path. Add hardware output-enable if the GPIO path cannot meet the fail-safe requirement.

### Packet sketch for the bench

| 16-bit word | Meaning |
| --- | --- |
| 0 | Sync marker, e.g. `0xD6A5`. Zero outside packets denotes idle. |
| 1 | Version, bounded payload word count and registered message kind. |
| 2 | Source and destination Node IDs. Source is checked against the stream owner. |
| 3 | Stream sequence, compared in the current epoch. |
| 4… | Defined payload for that message kind, e.g. MIDI bytes plus port IDs and timing, or effect parameter ID, value and edit correlation. The message schema defines exact widths. |
| Last | CRC-16 over header after sync plus payload, in wire order. Pick and freeze the polynomial/initial value with golden test vectors. |

An illustrative short message with three payload words uses **eight words total**. One auxiliary word per frame serializes that in up to eight frame periods from an available queue position, **about 167 µs**. Two words per frame reduce serialization to about **83 µs**. Queue wait, DMA service, receiver scheduling and render lead time are additional. Reserve bounded assembly time and re-sync after a lost fragment, invalid length or CRC. Sync/health records need their own service budget.

Four inputs on the TRS MIDI board can receive up to **12,500 serial bytes/s**, using 31.25 kbit/s with 8N1 framing. A stream with two auxiliary words per frame carries 12,000 eight-word packets/s before reservations. One-byte realtime events can therefore exceed that envelope if sent one event per packet. Start the four-input test with three auxiliary words per frame, then measure the admitted MIDI mix and reserve control/status capacity. Longer records change that estimate. A bounded batch format could reduce overhead while retaining per-port timestamps and order. Each output still has its own serial transmission limit. [Type A TRS MIDI board](../../hardware/trs-midi/README.md) · [MIDI electrical specification](https://midi.org/5-pin-din-electrical-specs)

## Firmware connector and bench proofs

- **Stack Setup** owns commissioning identity and schedule/epoch installation. **TDM I/O** owns PIO, DMA, frame alignment and pad direction. **TDM Packets** owns framing, sequence, CRC, queueing and typed encode/decode. A local Session, MIDI Router or DIN driver owns application behavior. The central contract headers define wire IDs and typed payloads together with the domain port declarations.
- **Prove one writer per lane first.** Drive counted PCM and packet patterns from Base and Processing at the same time. Add a third observer and verify that it sees both streams. Send a command between two followers with Base only providing the clock and schedule. Test concurrent MIDI, effect edits and PCM, measured clock/edge timing, worst queue delay and SRAM/DMA use.
- **Prove shared-lane handoff next.** Use two writers in guarded slot runs. Capture pad drive timing at each end of the lane around word and frame boundaries. Inject reset, FS/BCLK loss, DMA starvation and stale assignments. Require no driver overlap and no unauthorized command application. Validate degraded dry audio or mute when the expected source disappears.
