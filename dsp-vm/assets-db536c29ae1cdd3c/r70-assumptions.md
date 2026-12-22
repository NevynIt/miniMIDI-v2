# R70 · Capacity and assumptions for R62

[Replay and findings](README.md) · [Plan](plan.hpp) · [Full grid](results/capacity.csv)

**One 48 kHz frame lasts 20.833 µs.** The 12.288 MHz clock gives 256 bits on each of four shared MCU lines and two separate codec lines. Two-slot and four-slot Base connectors carry the same nets. More bays add no bandwidth. All projections below assume synced PCM16 stereo, adjacent left and right samples and no added wires.

## Inventory before slots

[Two-slot connector](../../../hardware/base-two-slot/interface/connector_pinout.csv) · [Four-slot connector](../../../hardware/base/interface/connector_pinout.csv) · [Discovery tree](../../../docs/product-guide/miniMIDI-v2.md#follow-the-i²c-tree)

Both flat Bases have four branches at mux 0x72, channels 0–3. The two-slot version puts two bays underneath. Probe each height 0x70, 0x71, 0x73, 0x77 even past a silent Spacer. Select channel zero, read that descriptor at 0x50, then close the path before selecting another. The shifted height saturates at 111. A fifth layer would alias the fourth. The Compact Base has a different profile.

[Discovery fixture](results/discovery.csv) enumerates four branches × four heights. The patchbay numbers the top-level positions across bays first, then advances the height. The mixed test places Audio on the first two levels and Processing on the next two. Actual board IDs and suitability need commissioning. Compute Zeros are simulated workers, with their own discovery still pending R53.

At 100 kHz model a probe byte, four two-byte mux commands, four address and pointer bytes and a 16–64 byte descriptor. Nine clocks per byte give **41.76–110.88 ms** for all 16 reads. This is serialized traffic only. Start, stop, settling, retries, faults and boot time add to it.

## What fits simultaneously

The full grid covers 17 splits of a 16-board stack plus 1–5 Zero cases, each with six guards and five MCU layouts. Use the same guard value on both buses to compare scenarios. The buses are independent. Read a different guard row for the codec side when their measured needs differ.

| Population | Inventory | Dedicated worker returns | Packed with 16-bit guards | D0 numbered with 32-bit guards | Codec duplex at 16 / 32 bits | Distinct playback alone |
|---|---:|---:|---:|---:|---:|---:|
| Processing ×16 | 16 | 3 | 16 | 6 | 0 / 0 | 0 |
| Audio ×16 | 16 | 0 | 0 | 0 | 5 / 4 | 8 |
| Processing ×8 + Audio ×8 | 16 | 3 | 8 | 6 | 5 / 4 | 8 |

These are separate transport ceilings. A stereo return consumes two PCM16 channels. An MCU return can enter an internal mix without consuming a distinct codec feed. The all-Processing stack has no analog codec. Clock loading, power, authorization, control traffic, SRAM, serializer resources and deadlines all gate real operation.

### Codec lines

[Audio pins](../../../hardware/audio/pin_connections.csv) · Fixed design in `09eab27:labs/orchestration/rounds/STANDALONE.md`, “Full stacks at 48 kHz”

- **CODEC_TX** carries ADC outputs through R18 and U6. At guard G the bound is `floor(256 / (32 + G))`, including wrap. Slot i starts at bit `i × (32 + G)`. Offsets, DSP framing, guard granularity and high impedance require verification for the exact part configuration.
- **CODEC_RX** feeds codec DIN from one Base writer. It can pack eight 32-bit feeds in playback-only mode. Several listeners may take the same feed if ADC output is isolated. Duplex reserves matching offsets in both directions. Playback-only and duplex figures are alternative cases.
- **ARM is latched.** U7 retains the edge until local reset. Verify all connected outputs before arming, including the idle ones. A low ARM line alone cannot release a stuck board. The model starts with verified idle outputs. A failed release keeps the slot reserved. Where isolation is unknown the physical bus must stay off.
- **Handoff** uses a simulated positive release and a separate verification before enabling the successor. The model serializes one change at a time and reserves the silent slot. One transfer uses 2 + 2 bytes for mux selection, 3 to write a register, 4 for pointer/readback and 2 + 2 to close. That is 135 clocks or 1.35 ms at 100 kHz. Count 1–4 transfers after confirmed release, then round up to a 32-frame boundary. The release wait itself is outside the quiet interval. Actual mute, settling, control scheduling, commit failure and recovery can extend the gap indefinitely.

| Guard bits per writer | 0 | 1 | 8 | 16 | 24 | 32 |
|---|---:|---:|---:|---:|---:|---:|
| Time in µs | 0 | 0.081 | 0.651 | 1.302 | 1.953 | 2.604 |
| Stereo ADC pairs | 8 | 7 | 6 | 5 | 4 | 4 |

### MCU lines

[PCM plus message proposal](../../../docs/firmware-research/08-tdm-peer-transport.md) · [Lane calculator](plan.hpp)

Layouts 0–2 place one Base stereo input on each used line. Each worker on that line can read it. At most four independent stereo inputs fit this arrangement. G includes the guard following Base and every return, including the last. For Base width B and return width W the per-line count is `floor((256 − B − G) / (W + G))`.

| ID and mode | Base / worker bits | Returns on four lines at G=16 / 32 | Full R22 maps at G=16, with / without inputs |
|---|---|---:|---:|
| 0 · Packed stereo | 48 / 32 | 16 / 8 | 4 / 12 |
| 1 · Stereo + status | 48 / 48 | 12 / 8 | 4 / 12 |
| 2 · PCM + messages | 64 / 64 | 8 / 4 | 8 / 8 |
| 3 · Numbered D0 | D0 reserved / 64 | 6 / 6 | 6 / 6 |
| 4 · Dedicated | D0 reserved / 64 | 3 / 3 | 3 / 3 |

**Why the first line is tight.** With 16-bit guards, `48 + 16 + 4 × (32 + 16) = 256`. No space remains for uplink votes. As an optimistic setup-only proxy, one I²C readback sequence per worker would need 21.6 ms for sixteen. A complete lease with identity, version, future frame and positive votes could take more. Per-frame sync and grants cannot both fit the 16-bit Base auxiliary field in the R67 format.

**Control or music.** At 32 frames per block a 16-bit auxiliary field yields 32 words or four illustrative eight-word packets. Allocate one packet to service and sync. That leaves three short packets per Base line in modes 0 and 1, seven in mode 2. Modes 1 and 2 return four or eight packets per worker before other traffic. Scheduling the full R67 number each frame in mode 2 instead consumes all Base message space. Allow at least 166.7 or 83.3 µs to serialize one packet at one or two auxiliary words per frame, before queue and scheduling delay.

**A fourth data line can buy control.** In modes 3 and 4, reserve one existing line D0 for a 32-bit exact frame number, 32 more control bits and three 64-bit stereo PCM-plus-message groups. That gives three stereo inputs and eight auxiliary words per frame. After one service record, 31 short packets remain per block. Each return lane waits 64 bits for the number and a word of lead. Mode 3 fits `floor(192 / (64 + G))` workers on each remaining line. Mode 4 uses one permanent writer on each and needs no turnarounds. The 64-bit delay, parallel reception, continuous voting, lease enforcement and PIO/DMA implementation are open. R67 used separate phases and separate output wires.

**R22 is a control stress case.** Independent 12-voice state needs 24 gate words per worker every block. After the eight service words a 48-bit Base field has room for only one such map per lane alongside audio. The no-input column spends the input bits on more maps. The calculation assumes compact fixed positions without further headers. Packet counts and full maps compete for the same space. Sparse events or a locally generated score could free room but change the workload.

## Power and clock load

These are intentionally broad **what-if inputs**, expressed at the 5 V source. Substitute measured values in [Stack](plan.hpp). Count the Base once, every fitted board once, then add activity only to the running figure. The Zero scenario uses the same worker range to expose count sensitivity. No USB loads, external accessories, rail losses, tolerance or protection margins have been measured here.

| Contribution | Startup mA | Running idle mA | Added when active mA | BCLK pF | FS pF |
|---|---:|---:|---:|---:|---:|
| Base and common wiring | 150–400 | 100–250 | included | 10–40 | 10–40 |
| Processing or Zero | 60–220 | 30–65 | 20–55 | 4–12 | 4–12 |
| Audio | 40–160 | 15–45 | 10–35 | 5–18 | 4–12 |

| Full stack | Startup mA | Running mA, mode 3 and G=32 | BCLK pF | FS pF |
|---|---:|---:|---:|---:|
| 16 Processing | 1,110–3,920 | 700–1,620 | 74–232 | 74–232 |
| 16 Audio | 790–2,960 | 380–1,110 | 90–328 | 74–232 |
| 8 + 8 | 950–3,440 | 620–1,600 | 82–280 | 74–232 |

The [Base prototype notes](../../../hardware/base/README.md) refer to a dedicated 5 V, 3 A source. Two startup ranges cross 3 A and the third approaches it. Actual stack supply margins are unknown. Startup precedes admission. Verify protection, inrush and far-end rail droop with all boards idle before considering stream limits.

At 12.288 MHz an ideal half-cycle is 40.69 ns. Against the 35 ns minimum in the fixed-design brief, nominal margin is only 5.69 ns per half. Doubling BCLK would give 20.35 ns per half. The pF inputs count idle loads and allow for the Audio MCLK path through R17. They cannot establish edge quality. Measure both clock levels, settling, phase, skew and driver turnoff on the loaded circuit.

## Time and memory per 32-frame block

Each full DMA direction costs 1.536 MB/s and two 1,024-byte blocks in the minimal ping-pong model. Four raw input lines alone cost 6.144 MB/s. Modes 0–2 assume RX and TX per occupied line. Modes 3–4 count D0 TX and each occupied RX. Add two directions for any provisioned duplex codec bank. At full mixed load this gives 20 KiB in mode 0 or 12 KiB in mode 3. This excludes enable masks, alignment, deeper scheduling rings, the mixer, ISR stacks, USB service and heap. Keep immediate queues internal. The optional 8 MiB PSRAM remains a model.

[Physical R22](../spread/README.md) used 120 MHz RP2040s, 32 frames at 48 kHz and a +2 scheduling lead. With 12 voices per board the fixed renderer peaked at 547 µs, leaving 119.67 µs. Checking two mono returns peaked at 34 µs and summing at 10 µs. General validation reached 207 µs and the 36-voice run missed 38 sends. The exact 48-voice take peaked at 719 µs, above one block. There is no linear throughput guarantee.

For a sensitivity test, retain that 547 µs Base job with its local part and charge 5–22 µs per extra mono channel beyond two. The low end assumes a cheap add and the high end divides the two stage maxima by two. This gives 547, 557–591, 567–635, 577–679 and 587–723 µs for one through five stereo returns. The fourth range crosses the deadline. This comparison omits new sync work. It is a reason to measure on both targets.

## Completed inputs

[Evidence checks](evidence.py) read committed data from the shared Git clone. They do not consume uncommitted sibling files.

| Input | What carries forward |
|---|---|
| Product and firmware research `cc9c782`, R70 brief and fixed design `09eab27` | Common connectors, address ladder and 48 kHz budget |
| R02 `79af7e0`, R22 `3213e96081f2` | Wire structures, FM score, time and digest |
| R28 `eb76f10bf6e1` | Count simultaneous resource costs and check the whole route |
| R37 `827357d5287d` | Three separate wires, 22,500 clean records, seven map changes, one stale grant refused and 232 scheduled absences per receiver |
| R38 `3a5842d90eb6` | A missed frame produced 304 multiple-enable positions including 181 opposed |
| R67 `c9f0fbe7274e` | Exact frame and positive votes on separate wires yielded zero wrong or multiple enables across 231,477 scored bits. Each periodic counterexample had 32 multiple enables. A lost final could silence ten samples |

R67's eight words held one frame identifier, four whole guards and three payload words. At 48 kHz that is 4.608 Mbit/s of payload per lane, enough for three mono PCM16 samples plus three auxiliary words in the research format. Its minimum apparent separation was 2.624512 µs across 1,566 transitions, with a minimum 2.583822 µs after a bin from each side. Independent time bases, pad delays and loading remain unresolved. Treat those observations as a separated-wire reference only. The R70 numbered projection changes the layout. **R39 stays deferred.**
