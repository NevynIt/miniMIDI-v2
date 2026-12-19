# Audio Buffers architecture interview

[Lab brief](BRIEF.md) · [Glossary](GLOSSARY.md) · [DSP track decisions](../dsp-vm/docs/adr/0018-device-local-audio-tracks.md)

**After the interview** · [R02 on the physical boards](docs/results/README.md) tested the +1 examples below alongside +2 and +3. [Switchback defaults to +2](docs/adr/0013-use-two-slots-for-r02.md) and uses C’s channel 2 for an aligned bypass reference.

Jill wants the freedom of patching a Eurorack instrument. Let players hear how feedback, shared writes and unusual timing interact. Make it possible to trace what happened and use [Panic and Resume](../orchestration/docs/adr/0002-stop-at-handoff.md#panic-stays-engaged-until-resume) deliberately.

## Round 1 · Jill’s decisions

These are design decisions. Hardware measurements remain separate.

| Question | Agreed behaviour |
|---|---|
| Q1 · Mixed stacks | [RP2040 and RP2350](docs/adr/0001-support-both-picos.md) can work together. An RP2040 can supply the clocks and USB connection for a stack that includes RP2350 boards. |
| Q2 · Buffer access | Programs use local numbered [buffer windows](GLOSSARY.md) for tables, shared values, audio tracks, delay lines and prepared regions of recordings. Each window has its own bounds, permissions and lifetime. |
| Q3 · Past and future | [Configure the track window ahead of time](docs/adr/0002-preconfigure-track-windows.md) according to available memory. Readers share retained history. A writer can prepare audio several time slots ahead. Connecting a reader requires no negotiation over storage. |
| Q4 · Dedicated boards | A board can run a sampler with its own SD reads, cache and voices. It receives timed events and sends rendered audio. A board can also specialize in recording, tape loops or effects. Dedicating one core to storage is an option to measure. |
| Q5 · Parallel paths | Offer [sample alignment at a mix](docs/adr/0003-selectable-latency-compensation.md) and a minimum-latency option for playing live. Preserve intentional delays in both modes. |

## Round 2 · Rotating tracks

| Question | Agreed behaviour |
|---|---|
| Q6 · Track sizes | Choose from a small set of [preconfigured windows](docs/adr/0002-preconfigure-track-windows.md). No individual track overrides. Q12 narrows this to four sizes. |
| Q7 · Now | A processor keeps the same reference for time slot zero throughout a call, even if the physical clock crosses a slot boundary. |
| Q8 · Sample access | Address whole time slots or individual samples across slot boundaries. At 48 kHz a tap 120 samples back gives 2.5 ms of delay when that history fits. |
| Q9 · Writable history | Processors sharing a track can read and write past, present and future samples in execution order. Later readers can hear an edit to the past. Earlier reads stand. |
| Q10 · Clearing | Clear the oldest samples as they become the furthest future slot. Preserve prepared audio as it moves through the present into history. |
| Q11 · Circular access | [Wrap relative reads and writes within the track](docs/adr/0004-writable-circular-tracks.md). Reaching the other side of a ring is a musical operation. |

## Round 3 · Sizes, sharing and outputs

| Question | Agreed behaviour |
|---|---|
| Q12 · Four sizes | An instrument requests one of [four power-of-two sample counts](docs/adr/0002-preconfigure-track-windows.md). The same sizes apply to RP2040 and RP2350. If the board cannot supply the requested size, loading fails. |
| Q13 · Common format | Use one sample rate, sample width and time slot length across all tracks on all boards. USB packet lengths can vary independently. |
| Q14 · History | Reserve the same future depth for every size. The current slot takes the same space on each track. All additional capacity extends the past. |
| Q15 · Shared paths | The microphone can feed one [shared track](docs/adr/0004-writable-circular-tracks.md#what-another-processor-hears). A recorder and a glitch processor read what is there when each runs. An edit is audible to subsequent readers of those samples. |
| Q16 · Overwrite | A write replaces a sample. Adding to it is an explicit operation. |
| Q17 · Outputs | [Run jobs cooperatively](docs/adr/0005-cooperative-playback.md). Normally leave samples alone while an output reads them. USB and TDM take samples independently. A late edit can be audible on just one output or partway through a transfer. |

## Round 4 · Ring dimensions and the audio clock

| Question | Agreed behaviour |
|---|---|
| Q18 · Audio format | Use 48 kHz signed 16-bit PCM on all tracks and between boards. Effects can use wider arithmetic internally. |
| Q19 · Time slot | Use 32 frames per time slot, or 1,500 slots per second. Sample and slot positions both wrap by masking. USB keeps its own packet cadence. |
| Q20 · Sizes | Use [8, 10, 12 and 14 address bits](docs/adr/0002-preconfigure-track-windows.md#four-ring-sizes). Each step quadruples the sample count. Sample width stays at 16 bits. |
| Q21 · Stack time | [TDM frame sync sets the audio clock](docs/adr/0006-count-tdm-frames.md). Align counters at startup. USB adapts to the shared rate. |
| Q22 · Rotation | Audio Buffers advances and clears all local rings on each board. A processor reads or writes relative to its stable reference. |
| Q23 · Missed work | A late processor [resumes at the current slot](docs/adr/0006-count-tdm-frames.md#if-work-falls-behind), skipping missed audio renders. Q27 applies the same principle to musical MIDI in the transport. |

Use the three future slots discussed in Q19 as the working layout. They give 2 ms of space ahead. The amount of time an effect or a link actually needs remains a separate question.

## Round 5 · MIDI tracks and TDM connections

| Question | Agreed behaviour |
|---|---|
| Q24 · Processing cadence | Confirmed in round 6. Normally run one local processing pass per [time slot](docs/adr/0006-count-tdm-frames.md#what-one-slot-holds). A chain processes 64 bytes per mono track every ⅔ ms. |
| Q25 · MIDI timing | Confirmed in round 6. Keep audio aligned by sample. The time slot sets the timing of an inter-board MIDI batch. Apply the messages in order without individual sample timestamps. |
| Q26 · Scheduling | When a note is due, the sequencer hands it to a [MIDI track](docs/adr/0007-send-midi-in-time-slots.md) or a [buffered send](docs/adr/0008-buffer-transmit-bursts.md). Send each completed slot alongside audio. The receiver has no queue of notes scheduled for future playback. |
| Q27 · Missed MIDI | Skip the missed slot. The transport leaves its messages behind, even if a release is lost. |
| Q28 · TDM patching | Expose [assigned TDM channels](docs/adr/0006-count-tdm-frames.md#what-the-patchbay-sees) as Patchbay sinks for sending and sources for receiving. A and C can both listen to B’s single audio transmission. |
| Q29 · Echo | DSP-VM on C mixes the incoming sound with a delayed tap from the same size 3 track. Audio Buffers supplies the history. Send the resulting output to A. |

## Round 6 · Circular MIDI tracks

| Question | Agreed behaviour |
|---|---|
| Q30 · MIDI history | [MIDI tracks](docs/adr/0007-send-midi-in-time-slots.md#circular-midi-tracks) rotate with audio. Read and write past, present and future slots with wraparound. Preserve prepared messages as their slot becomes current. |
| Q31 · MIDI capacity | Start with 64 bytes of payload per slot, enough for eight local short MIDI records. Keep a separate count per slot. An instrument can [write additional messages ahead](docs/adr/0007-send-midi-in-time-slots.md#a-ten-note-chord) and check remaining room on its next pass. A full direct slot rejects additional messages. Q34 adds a buffered alternative. |
| Q32 · Multiple listeners | A musical MIDI send can supply several Patchbay sources on different boards, just like audio. Device-specific commands and replies retain explicit addresses. |

## Round 7 · Routing, bursts and TDM channels

| Question | Agreed behaviour |
|---|---|
| Q33 · Prepared messages | Route an instrument’s prepared slot through the connections active when the slot is processed. A repatch before then can change the destination. |
| Q34 · Bursts and merges | Offer a [bounded transmit queue](docs/adr/0008-buffer-transmit-bursts.md) to producers and merges before the fixed slot limit. Fill available space and hold the remainder for later slots. Keep direct writes available. A full queue can still lose messages. |
| Q35 · Panic | Clear future musical slots and queued musical messages. Keep silence requests and control traffic available. Resume admits fresh traffic. [Normal Stop](../orchestration/docs/adr/0002-stop-at-handoff.md) preserves accepted events. |
| Q36 · Channel assignments | Configure each [recurring 16-bit position](docs/adr/0006-count-tdm-frames.md#configuring-a-tdm-channel) at setup for audio, MIDI or other inter-board data. A channel carries 64 bytes per ⅔ ms before framing. Other message producers can use the same buffering service. |

## Round 8 · Buffered sends and system traffic

| Question | Agreed behaviour |
|---|---|
| Q37 · Defaults | Buffer sequencer outputs and MIDI merges by default. Other producers can choose. Avoid adding queues automatically at each stage of the same path. |
| Q38 · Independent outputs | Give each [buffered output](docs/adr/0008-buffer-transmit-bursts.md#where-to-put-the-queue) its own queue. One TDM send serves all of its listeners from that queue. |
| Q39 · Queue capacity | Start with 64 short MIDI records per enabled queue. They take 512 bytes plus bookkeeping. A MIDI time slot still holds eight records. |
| Q40 · Delivery order | [Send in arrival order](docs/adr/0008-buffer-transmit-bursts.md#queue-behaviour). Use available space immediately, including for a single message. |
| Q41 · Full queue | Reject the new message, count the drop and make the failure visible to the producer. Keep the existing queue intact. |
| Q42 · System communication | Reserve at least one [system channel](docs/adr/0006-count-tdm-frames.md#essential-system-traffic) for essential traffic. Keep bulk transfers separate. |

## Round 9 · Channel maps and messages on the wire

| Question | Agreed behaviour |
|---|---|
| Q43 · System channel | Reserve channel 0 on each active lane. The bus manager coordinates assignments during discovery and setup. Each writer [advertises its lane’s active map](docs/adr/0009-advertise-lane-maps.md) on that system channel. |
| Q44 · Direct communication | Peers exchange addressed commands and replies directly on their respective lanes. A can supply clocks without relaying the traffic. |
| Q45 · Virtual cables | Each TDM channel configured for MIDI is one virtual cable. It supports all 16 conventional MIDI channels. |
| Q46 · Short MIDI | Use [four bytes per short message](docs/adr/0007-send-midi-in-time-slots.md#what-goes-across) in length, status, data 1, data 2 order. Keep the eight-byte representation in local memory. |
| Q47 · Message boundaries | Each message channel starts a fresh [64-byte block](docs/adr/0009-advertise-lane-maps.md#what-goes-in-a-block) every ⅔ ms. Include type, useful length, sequence information and checksum. Split longer transfers across blocks. PCM remains continuous. |
| Q48 · System flags | Start each system block with flags independent of the ordinary message queue. Keep Panic visible until explicit Resume, including in otherwise idle blocks. Q49 fixes the first word. |

### Example channel map for R02

The [bench wiring](../environment/BENCH.md#signal-ownership) fixes the three lane writers. The following example uses mono audio and gives every writer the same position for system traffic. Channel numbers are local to the lane.

| Lane | Writer | Channel 0 | Channel 1 | Channels 2–15 |
|---|---|---|---|---|
| D0 | A | A’s system traffic | Phrase MIDI for B | Unassigned |
| D1 | B | B’s system traffic | Dry synth for C and A | Unassigned |
| D2 | C | C’s system traffic | Echo mix for A | Unassigned |

A supplies the bit clock and frame sync. B can send a command directly to C on D1. C can reply on D2. Each channel contributes two bytes per frame, or 64 bytes across the 32 frames of a time slot. A returns the audio to the computer over USB.

## Round 10 · System blocks and discovery

| Question | Agreed behaviour |
|---|---|
| Q49 · First word | Begin every [system block](docs/adr/0009-advertise-lane-maps.md#what-goes-in-a-block) with eight flag bits followed by an eight-bit block type. Assign one flag to Panic and keep seven in reserve. |
| Q50 · Listening | Every active board listens to channel 0 on all active lanes, even with no musical route. Process recognized flags on a valid block even if its payload type is unfamiliar. |
| Q51 · Channel map | Advertise channels 1–15 in order using one signal type byte and one local port byte per entry. The [30-byte map](docs/adr/0009-advertise-lane-maps.md#one-block-describes-the-lane) fits in a single system block. |
| Q52 · Advertisements | Send the map at activation, on change and every 100 ms. That is one periodic advertisement every 150 time slots. |
| Q53 · Initiating Panic | Any board can request Panic. All boards respond, regardless of which one manages the bus. |
| Q54 · Propagation | [Advertise only locally originated requests](docs/adr/0009-advertise-lane-maps.md#panic-requests-and-rig-state). A listener enters Panic without echoing the request. Only explicit Resume can restart musical output. |

## Round 11 · Resume and peer recovery

| Question | Decision or open point |
|---|---|
| Q55 · Resume | [One explicit Resume](docs/adr/0010-resume-the-rig.md) from any board clears all earlier Panic requests. |
| Q56 · Simultaneous actions | Panic wins a tie in the same time slot. A newer Panic takes precedence over an older Resume. |
| Q57 · Repeated actions | [Leave the four bytes available](docs/adr/0010-resume-the-rig.md#q57--cost-of-repeating-an-action) in ordinary system blocks. Prefer a distinct message type for explicit Resume. Defer any extra fields for repeated actions until needed. |
| Q58 · Clearing | [Panic clears the live musical rings](docs/adr/0010-resume-the-rig.md#what-panic-clears), including history and future data. Recordings, tables and private instrument memory remain with their owners. |
| Q59 · Peer loss | With clocks still running, silence the missing board’s streams, mark its ports unavailable and keep unaffected routes playing. |
| Q60 · Rejoin | [Restore matching connections](docs/adr/0010-resume-the-rig.md#if-a-board-disappears) automatically once identity, assignment and synchronization are verified. Use fresh data and respect the rig’s current Panic state. |

## Round 12 · Moving tracks and physical I/O

| Question | Agreed behaviour |
|---|---|
| Q61 · Local sizes | Each board chooses its own [ring size](docs/adr/0002-preconfigure-track-windows.md#four-ring-sizes) for a channel. A can keep a short copy of B’s sound while C retains enough for an echo. |
| Q62 · Receive history | Keep filling every configured receive ring while the link is active, even with no local listener patched in. A new listener can immediately use the retained history. [Panic and peer loss](docs/adr/0010-resume-the-rig.md) still apply. |
| Q63 · Shared timeline | [Keep the transmission’s slot number on reception](docs/adr/0011-keep-wire-slot-numbers.md). With slot 100 in flight, normally use completed input through 99 to prepare output 101. Slot 100 is a blind spot for live I/O. The time available to meet this schedule needs measuring. |
| Q64 · Physical I/O | Present a [continuous sequence of samples](docs/adr/0011-keep-wire-slot-numbers.md#reading-across-slots) per audio track. TDM, USB and I²S adapters handle their own transfer buffers, channel packing and lengths. |

## Round 13 · What a processor sees

| Question | Agreed behaviour |
|---|---|
| Q65 · Sample zero | Give each processor [input and output windows starting at zero](docs/adr/0012-position-processor-windows.md). The board chooses their positions. Programs can still explicitly address the shared timeline and circular tracks. |
| Q66 · Received MIDI | [Use the same timing as audio](docs/adr/0007-send-midi-in-time-slots.md#following-a-note-through-r02). With the usual offsets, A’s MIDI in 100 can trigger B’s sound in 102 and C’s processed sound in 104. |
| Q67 · More processing time | A board can configure a computation to prepare [one, two or three slots ahead](docs/adr/0012-position-processor-windows.md#how-far-ahead-to-write). The choice stays local. The board must still sustain 1,500 slots per second. |
| Q68 · USB buffering | First try [using the existing track rings](docs/adr/0011-keep-wire-slot-numbers.md#reading-across-slots) with independent USB sample positions and the required packet buffers. Add a separate application queue if measurements justify it. |

## Round 14 · Deadlines and alignment

| Question | Decision or open point |
|---|---|
| Q69 · Late work | Keep Q23 as the starting point. A tenth of a slot (about 67 µs) is an illustrative target for one instrument. Measure actual completion against the output deadline. Whether to catch up on pending work stays open. |
| Q70 · Cable edits | [Route prepared material when the connection is used](docs/adr/0005-cooperative-playback.md#changing-a-cable). A cable edit leaves already delivered samples in place. |
| Q71 · Reporting latency | Deferred. Processor time can vary while the selected input and output slots stay the same. First measure a bypass path. |
| Q72 · Alignment | Keep [alignment optional at the mix](docs/adr/0003-selectable-latency-compensation.md). A patch or Lua could choose a fixed delay. How much to automate remains open. |
| Q73 · History | Deferred. Try a direct track with enough history for the selected delay before deciding how to handle a short ring. |

### Two listening comparisons

These are offline illustrations using four seconds of the [Duet USB capture](../usb-descriptors/DUET.md) starting at 0.25 s. Each comparison repeats the passage after half a second of silence. The timing changes are synthetic.

1. **Missed slots.** Each of 6,000 blocks arrives ⅔ ms after the previous one. One worker starts as soon as both the input and worker are free. Every 120 blocks, 119 jobs take 60 µs each and one takes 860 µs. This averages exactly 10% of one core. Measuring against the start of the assigned output slot gives 50 misses at +1 and none at +2. Steady work at the same average has zero misses at either setting. The first excerpt silences the 50 missed blocks to make them audible. The second keeps them. This assumes independent transport, omits DMA overhead and leaves the hardware behaviour on a miss open.
2. **Parallel paths.** Mix the passage equally with a bypass copy delayed by 64 frames, then delay the direct copy by the same amount. The first mix measured 3.23 dB lower in RMS level. The listening excerpts match RMS levels within 0.01 dB so the change in tone is easier to hear. The [R02](../orchestration/rounds/PLAN.md) return alone requires no parallel mix.

The [RP2040 Harmony measurements](../dsp-vm/docs/midi.md#harmony-on-the-rp2040) provide a hardware comparison. The original build missed 15 of 13,940 deadlines at a median 38.12% DSP core load. The updated build missed none in 13,946. Both used 64-frame blocks. The 32-frame workloads above are examples, independent of those measurements.
