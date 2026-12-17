# DSP-VM scope review

**One lab for audio, MIDI and mixed programs.** Start with the [audio workbench](#agreed-implementation-prompt), [MIDI Signal Processing](#midi-signal-processing) or [a program that plays bass from a voice](#play-the-bass-with-your-voice). The [brief](BRIEF.md) and [decision records](docs/adr/) cover all three.

## What makes the experiment convincing?

| Question | Answer |
|---|---|
| What would a DSP engineer add? | Reproduce a live glitch at the same sample, find its cause, and keep the recording as a regression test. |
| What is the raw evidence? | Jill’s original instruction words, wave operators and test inputs. For a live run, the samples entering the VM, program, starting state and timed events. |
| Which methods and tools? | Use impulses, sweeps and captured audio. Subtract reference renders, vary block boundaries, inspect spectra, exercise the browser with Playwright and run malformed programs under C++ sanitizers. |
| What proves it? | Known impulse positions and amplitudes, independent native reference output, matching replay traces, and measurements of memory, render time and missed audio deadlines. |

## Agreed implementation prompt

Complete the entire [DSP-VM brief](BRIEF.md) under the [lab guidance](../AGENTS.md). Build on Jill’s original code and notes at [0554c951](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5). Use the same portable C++ engine on PC and in the browser. Preserve attribution and explain what changed.

Follow the [agreed design decisions](docs/adr/). Demonstrate a program built from arithmetic, reuse it alongside a native operator, route independent inputs and outputs with mono and stereo presets, and edit during playback. Verify that a broken draft leaves the active sound intact and that the versioned program travels from browser to PC.

Make these sessions work end to end.

- **Play.** Edit and assemble a pluck that combines a native wave and scripted behaviour. Inspect operators from an automatically generated signal-flow diagram. Hear attack and release. Save editable source, a portable compiled program and a session separately. Reload the program on PC and inspect its disassembly.
- **Control.** Give a numbered cutoff register a name, range, unit and default. Confirm the direct operand in disassembly. Drive it from a generated control, a simple simulated MIDI surface with configurable CC bindings and optional browser MIDI input. Test the CC path on PC without a browser. Publish a level for a surface meter. Demonstrate modulation by varying the index of a bounded indirect lookup.
- **Process.** Choose a live input device, loop a WAV or use a generated signal. Try distortion, voice modulation and feedback delay. Compare dry, wet and bypass by ear, waveform and spectrum. Record and export WAV.
- **Investigate.** Capture a click inside a running delay at a breakpoint while playback continues. Rewind, replay, step through source and instructions, inspect registers and buffers, fix the fault and compare the same passage. Verify that observation leaves sound unchanged. Try a compatible edit during an echo and compare with a clean restart.
- **Recover.** Try malformed code, a bad buffer index and an endless loop. Bound the work, retain the fault context and highlight the failing instruction. Mute failed generators and bypass failed effects where safe.

Prototype choices an experiment can settle, including numeric representation and dispatch granularity. Compare the same sounds, event timing and workloads. Recommend and implement the option supported by measurements. Reserve product and preference choices for the user.

Test the full instruction set. Compare PC, WASM and independent references with explicit tolerances. Report actual results, skipped checks and limits. Distinguish VM work limits from audio deadlines and measured host behaviour from future Pico performance.

## MIDI Signal Processing

**Play one key, hear three. Sing a rhythm, trigger a bass line.** These scores exercise MIDI and audio in the same authoring environment. The [implementation and measured results](docs/midi.md) cover seven authored programs. The questions below preserve the original review and its proposed comparisons.

| What to explore | First comparison |
|---|---|
| A MIDI effect | [Write all of Harmony](#play-c-hear-d-major), including the releases. Compare its output with an independent native filter. |
| An empty MIDI window | [Follow Pulse](#run-with-no-incoming-notes) and emit CCs while the keyboard is idle. |
| A mixed program | [Follow a voice](#play-the-bass-with-your-voice) once and use its envelope for both sound and notes. |

Start with the existing assembler, interpreter and debugging tools. The program chooses its local outputs. Patchbay connects the ports. A [sequencer](../sequencer/SCOPE.md) can supply musical time and record the result. Test with simulated neighbours. [Measure VM reuse](#can-one-vm-process-both-audio-and-midi) before choosing an implementation.

### Program inputs and outputs

The decisions below use question numbers from the DSP-VM review. The [starting point](#can-one-vm-process-both-audio-and-midi) used audio channel counts and interpreted MIDI in the instrument host. The current assembler also accepts named ports and whole MIDI windows.

| VM review | What the author can expect | Check in the workbench |
|---|---|---|
| Q1 · [Activation](docs/adr/0025-run-active-programs-independently-of-port-wiring.md) | An active modulator runs with no public inputs or outputs. | Disconnect its last reader, reconnect later and check that its phase advanced. |
| Q2 · Named ports | Declare several audio and MIDI inputs and outputs. The assembler gives the program local numbers. Patchbay owns the cables. | Give Vocal Bass separate Keyboard and Controls inputs, a mono mic, independent Monitor L and Monitor R audio outputs and separate Bass and Lights MIDI outputs. |
| Q3 · [Original input](docs/adr/0026-preserve-short-midi-messages-for-programs.md) | An author can inspect the messages delivered to the instrument, whether or not it uses a voice allocator. | In Glass, trace the original attack and the voice assigned to it separately. |
| Q4 · Message coverage | Support all short MIDI 1.0 messages. Investigate SysEx separately and leave MIDI 2.0 open. | Compare passthrough bytes for notes, CCs, pressure, pitch bend, Program Change, short System Common and System Real-Time messages. Distinguish Note On with velocity zero from Note Off. |
| Q5 · Actions | A sink can write a shared value or invoke an explicitly available native operation with no signal outputs. | Press C7, count one action and confirm that no message was emitted. |
| Q6 · Stop | An ordinary sequencer Stop leaves autonomous modulation running. The patch author decides whether to react to Stop. | Try a tempo-synced Pulse driving tremolo and CC74. Keep moving at the last tempo through the release. Today's Pulse runs freely in Hz. |

### Inside an instrument

**Q7–8 · [The instrument interprets its inputs](docs/adr/0027-let-instruments-interpret-their-inputs.md).** Try two instruments with the same public ports. One uses the standard allocator to distribute notes across six voices. The other remembers the held notes across windows and uses the rhythm of a second player's input to sound a harmony derived from the entire chord. Change one held note and hear the harmony change on the next hit. The author chooses the parts, their order and the meaning of each input.

**Q9, Q41–42 · A tick is one musical moment.** Keep both messages in a release and retrigger. Preserve supplied input offsets for passthrough and inspect audio at individual frames. Generating MIDI needs [no frame scheduling or sorting](#playing-across-inputs). Measure the time it takes a note to reach the next instrument.

**Q10 · Live stepping and replay.** At a live breakpoint, stepping an instruction performs its action. Replaying a capture simulates external actions and displays them. Enable output explicitly to audition a replay. Check with an observable counter and a MIDI receiver. Reconstructing earlier state while seeking must not repeat actions on real devices. The [manual audio pause](docs/adr/0012-pause-and-capture.md) still applies.

**Q11, Q13 · Transport signals.** Route Clock, Start, Continue and Stop from an internal or external source as ordinary MIDI. The instrument decides how to respond. It can take clock from one input and melody from another. A transport Stop, a debugger pause and a voice's stop hook have separate meanings.

**Q12 · Voice control.** Offer the standard allocator as a compiled component. Write an alternative entirely in assembly that explicitly starts and releases voices. Split low notes across voices 1–3 and high notes across 4–6. Compare the assignments and the resulting attacks and releases.

**Q14 · [Merged inputs](docs/adr/0026-preserve-short-midi-messages-for-programs.md).** Play C4 on channel 1 from two keyboards. A merged port delivers both attacks in order without revealing which keyboard supplied either one. Connect them to two named inputs and demonstrate different responses to the same bytes.

**Q16 · [Back belongs to recorded traces](docs/adr/0029-keep-back-in-recorded-traces.md).** Step forward during a live pause. Use [Back](web/tape.js#L172-L178) to revisit an instruction in a recording. Check that stepping over a live action performs it once and that tracing it backwards, seeking and reconstructing the program do not repeat it.

**Q17 · Writing a filter.** Make an ordinary block loop over the ordered records the foundation. Provide [per-event shorthand](#writing-midi-in-assembly) that the assembler expands into that loop. Compare both forms on a transposer and inspect the generated instructions. The loop has zero iterations on an empty input. [Block work can still generate output](docs/adr/0022-expose-the-whole-window.md).

### One buffer inventory

**Q15 · [Fixed storage and overflow](docs/adr/0028-use-the-device-buffer-map-for-midi.md).** Reserve MIDI storage from the same fixed pools as audio and other data. When an output fills, keep the complete records already written and drop the excess. Trace the loss, including a missing release. A program can check capacity before emitting a chord.

**Q18 · Word access.** Read and write the words of a MIDI buffer directly where permitted. Demonstrate that convenient MIDI operations and direct access agree, including high bits, zero data bytes and short messages. Test every numeric profile without applying audio scaling or clipping.

**Q19 · Signal inputs.** Give a recorder and a transposer the same read-only input. Reverse their execution order and verify that the recorder always receives the original. Compare safe storage reuse with a copy. Repeat with deliberately shared writable storage to demonstrate the effect of execution order.

**Q20 · One output list.** Start with one MIDI output buffer per program instance. Alternate Bass notes with Lights CCs. Inspect the local port on each record, verify the order, then fill the list with CCs and observe the next note being dropped. Both outputs draw from the same capacity.

For a sizing example, use the [workbook's 96-cell short buffer](docs/original-buffers.md#agreed-target-design) with 16-bit cells. Its 192 bytes hold 48 four-byte records or 24 eight-byte records if counts are stored separately. These are illustrative layouts. Check that the actual encoding preserves port, original message and required timing. The proposed 48-frame tick and the physical capacity are independent.

Use 16 attacks as a burst, matching the [USB example's maximum input count](../usb-descriptors/src/engine.hpp#L8-L9). Harmony produces 48 messages. Check the last message that fits and the first one lost. Repeat with releases and with mixed output ports. Report usable capacity after metadata, peak storage, copies and execution cost in each profile.

### Follow a note back to its instruction

**Q21 · Clickable MIDI trace.** Record Vocal Bass. Align microphone audio, the envelope, MIDI input, bass gates and CC74 on one timeline. Click the second bass attack and jump to the instruction that generated that particular occurrence. Show the program instance, source line, registers, buffer contents and the relevant inputs. Repeat with two identical attacks at the same instant to check that each selects its own execution step.

**Q22 · [Writing and handing off](docs/adr/0028-use-the-device-buffer-map-for-midi.md#finish-the-list-before-handing-it-over).** Append D4, then overwrite the pitch with E4. A single step over the append should show D4 in the buffer. At handoff the receiver gets only E4. Find both writes from the recorded result.

**Q23 · Follow one value at a time.** Use the existing replay and Last writer tools on demand. Follow the pitch register to an earlier held key and the trigger to a microphone sample through the envelope. Follow actual reads and writes across programs and windows. A note can have several contributing inputs or none. Stop at a native operation or the edge of retained history when no finer evidence exists. Avoid continuously logging every dependency.

**Q24 · Musical breakpoints.** In Studio, try an F♯2 on the bass output, CC74 above 100, a failed append to a full MIDI buffer and an assignment to voice 3. Use simple conditions on the existing debugger. Show enough state to explain the stop. Keep the hardware playback path free of debugger bookkeeping.

**Q25 · What if I played it differently?** Edit the pitch, velocity or timing of a recorded MIDI input on a trace branch. Recompute the result and compare it with the original using the same microphone recording. Keep the comparison within the existing branch and memory limits.

**Q26 · [Keep the live stop](docs/adr/0029-keep-back-in-recorded-traces.md).** Pause at a live breakpoint. Visit an earlier note in a recorded trace, step back and edit that branch. Return to the exact live instruction and verify its original registers and pending outputs. Resume without sending any action twice.

Keep the trace on the host under the [existing history budget](docs/adr/0011-host-trace-branches.md). Verify that tracing leaves outgoing messages and audio unchanged. This is a workbench extension. The current [Last writer](docs/studio.md) can already locate a register or cell write.

### What reaches the next instrument?

Run these [handoff tests](docs/adr/0028-use-the-device-buffer-map-for-midi.md#invalid-records-and-failed-programs) with an unrelated part playing continuously.

| VM review | Test | Expected MIDI |
|---|---|---|
| Q27 · Invalid record | Prepare D, F♯ and A. Overwrite the middle record's output with an invalid port. | D and A arrive in order. Studio shows the rejected record. |
| Q28 · Fatal fault | Prepare all three, then access memory out of bounds before handoff. | None of the three arrives. The failing instance stops. Its earlier shared writes and earlier deliveries remain observable. |
| Q15 · Capacity | Try to append the three notes with room for two. | D and F♯ arrive. A is lost. The instance continues. |

### One key, two results

**Q29 · Change a held chord.** In the Harmony example, hold C4 to sound D4, F♯4 and A4. Change major to minor while holding the key. Send F♯4 off followed by F4 on. D4 and A4 keep sounding without retriggering. On release, end the three notes actually sounding. Write this behaviour in the patch so another author can choose a different response.

**Q30 · Studio.** Assign a physical MIDI keyboard, computer keys or generated events to a program input. Try the output on Glass, an explicitly selected external MIDI device and the MIDI monitor. Inspect both directions. Keep general connection editing in Patchbay.

**Q31 · Pico and Pico 2.** Use the same assembly harmonizer on both stock boards. Embed the demo patches in the firmware. Connect one USB data cable and send C4 from the host.

```text
                                        ┌→ USB MIDI out → record D4 F♯4 A4
USB MIDI in → Harmony → one chord list ──┤
                                        └→ instrument → USB audio out → hear the chord
```

Check that each generated attack and release appears once on the MIDI return, that the input C4 does not leak through, and that the local instrument plays the same list. Record both streams together. Check the held-chord change and release tail. The [existing Prism adapter](pico/usb/README.md#integration-contract) receives MIDI and returns audio. The [Harmony adapter](pico/usb/engine.cpp) also returns generated MIDI. Report host comparisons, firmware builds and physical board results separately.

### Play C. Hear D major.

Play C4. Patch only the harmonizer's output to Glass. Write the program to emit D4, F♯4 and A4.

```text
           input                      output
P-85 ──► [ C4 on  ] ──► Harmony ──► [ D4 on,  F♯4 on,  A4 on  ] ──► Glass
P-85 ──► [ C4 off ] ──► Harmony ──► [ D4 off, F♯4 off, A4 off ] ──► Glass
```

Connect the usual processed source to a recorder to capture three notes. Choose **Before Harmony** to record only the original C. A C major version would emit its own C4, E4 and G4. Every output follows the same rules, including the C4 whose pitch happens to match the input. To hear the original key alongside D major, add an explicit route from Before Harmony or write the program to emit a fourth note.

The input gate lasts from the incoming C4 attack until its release. The program can remember which notes it has emitted across many windows. On the input release it can emit the corresponding releases through the outputs it used. The receiving instrument owns its voices and sound tails.

#### Two keys, one shared note

**Q46 · Hold A4 across two chords.** Play C4 and G4 through Harmony on one output and channel. Keep a small counter per output pitch in the assembly patch. Send an attack when the count rises from zero and a release when it returns to zero. The VM has no general note ownership policy.

| Gesture | What Harmony sends | A4 count |
|---|---|---|
| Press C4 | D4, F♯4, A4 on | 1 |
| Add G4 | C♯5, E5 on | 2 |
| Release C4 | D4, F♯4 off | 1 |
| Release G4 | A4, C♯5, E5 off | 0 |

Listen for one continuous A4. Verify one attack and one release for A4 on the MIDI return. Repeat with the keys released in the opposite order.

#### Two meanings of “harmony off”

| Setup | What reaches the filter | Why a held key matters |
|---|---|---|
| Connected, running a passthrough program | C4 on arrives. The program emits a matching C4 on. | The program can remember C4. A control on another input can bring in harmony while the gate is active. |
| Filter disconnected, keyboard patched straight to Glass | Glass receives C4 directly. The disconnected input receives nothing. | The filter has no record of that attack from this path. Connecting a cable and changing a parameter are different operations. |

Test both. Pulling a cable leaves no special route for a later release. The lifetime of a program's private state during replacement is a different question.

### Write the program

| Topic | What to carry forward |
|---|---|
| Filter authoring | Write all of Harmony in assembly. Its musical choices and gate behaviour belong to the filter program. |
| VM reuse | Test the same DSP assembler, opcodes, interpreter and program flow first. MIDI Signal Processing (MSP) names the workload. Measure which runtime changes it needs. |
| Time | Collect messages over short windows, let the program inspect the window and dispatch its output. Jill is comfortable with a few milliseconds of latency. Measure the whole chain. |
| Ports | The program can choose different outputs for different messages. The patchbay connects those outputs to the rig. Use the [common output list](#one-buffer-inventory) first. |

#### Writing MIDI in assembly

**Q32–35 · Start with a fixed major chord.** This is the agreed source design for the experiment. This example assembles in the current VM. Play and release C4. Both actions produce D4, F♯4 and A4 in the corresponding tick, with the original status, channel and velocity. The [held chord change](#one-key-two-results) and [shared A4](#two-keys-one-shared-note) add state to this simple example.

```asm
.in  midi keys
.out midi chord
.group m auto midi

block:
  each m, keys, notes
    iadd m.key, 2
    emit chord, m
    iadd m.key, 4
    emit chord, m
    iadd m.key, 3
    emit chord, m
  end
  ret
```

| Source | What the author controls |
|---|---|
| Q32 · `.in` and `.out` | Name each port. A mixed patch can also declare `.in audio mic`, `.in midi controls`, `.out audio left`, `.out audio right`, `.out midi bass` and `.out midi lights`. Keep existing audio sources using `.io` working. |
| Q33 · `.group m auto midi` | Use a [register group](docs/adr/0021-native-register-groups.md) for a working message. Inspect the original status byte in `m.status`, the channel where applicable in `m.channel`, the local input in `m.port` and a supplied input offset in `m.time`. For notes, `m.key` and `m.velocity` name the same data as `m.data1` and `m.data2`. |
| Q34 · `each` … `end` | Walk the ordered records with `each m, keys`. Add `notes` for attacks and releases. Try `each m, controls, cc` or `each m, clock, start`. The assembler generates the loop and tests. Authors can also inspect the whole input directly. |
| Q35 · `emit chord, m` | Append a copy to the [output list](docs/adr/0028-use-the-device-buffer-map-for-midi.md). Changing `m.key` for the next note leaves the input and earlier copies intact. The program can still edit an output record directly before handoff. |

**Q36 · Make a note from scratch.** An audio crossing can trigger this fragment even when the MIDI input is empty. The patch also chooses when to release the note.

```asm
make m, note_on, 1
lit m.key, C2
lit m.velocity, 100
emit bass, m
```

Accept ordinary numbers and musical spellings such as `C4` (60), `Fs4` (66) and `Bb3` (58). Verify that both forms produce the same code.

**Q37 · See the cost.** In Studio's hex view, follow a source line through its expanded instructions to their encoded bytes. Show the register numbers allocated to fields and any temporary registers the loop uses. Compare the expansion against a hand-written loop. Measure the layout and cost before choosing the instruction encoding.

#### Playing across inputs

**Q38 · One pass over all MIDI inputs.** `each m, *` walks the combined input as delivered. For timed inputs, keep chronological order and delivery order for ties. Branch on `m.port` to distinguish a keyboard from a chord selector. Named loops let the author deliberately process one port first. Try the [two changes of output](#which-instrument-does-the-program-play) below.

**Q39 · Playing and releasing a key.** `each m, keys, attack` selects Note On with positive velocity. `each m, keys, release` selects Note Off and Note On with zero velocity. Check both raw encodings through [passthrough](docs/adr/0026-preserve-short-midi-messages-for-programs.md).

**Q40 · From a voice to a velocity.** Make the conversion explicit in the program. Test every numeric profile, including saturation at the limits. A patch can shape the response before conversion.

```asm
to7   m.velocity, envelope
from7 brightness, m.data2
```

`to7` maps the range 0–1 to 0–127, rounding to the nearest integer and saturating at the ends. Check 0 → 0, 0.5 → 64 and full scale → 127. `from7` maps a seven-bit value back to the normalized signal range. Raw MIDI access stays exact.

**Q41–42 · Generated notes.** `make` needs no automatic frame stamp. `emit` appends to the output list for this tick. At [handoff](docs/adr/0028-use-the-device-buffer-map-for-midi.md), read the finished list as written. Try a note prepared in the block hook followed by a microphone trigger in the sample hook. Both reach the next stage in the same list. Studio can show which sample triggered the second note without the VM sorting either message by frame. Test the connection to a receiver that expects timed input separately.

**Q43 · Pick an output while playing.** `emit selected_output, m` takes a local output number from a register. Compare with `emit bass, m` for the same destination. Use the same [invalid record behaviour](#what-reaches-the-next-instrument) for an unknown port.

**Q44 · Receive a batch.** Run Harmony before its local synth. Apply the whole generated batch in buffer order before the synth renders its first sample of that tick. Trace the three attacks, then the first sample. Repeat with a release followed by a retrigger and check that both hooks run. Test existing timed inputs separately with their supplied offsets.

#### A window can contain rests, chords and retriggers

Queue only actual messages. Skip the gaps without closing held gates. A message with a zero data byte still counts. Keep the input port, timing and delivery order available, including two events at the same instant.

| Window | Input buffer | Output buffer for D major | Input → output counts |
|---|---|---|---|
| A | C4 on | Start D4, F♯4, A4 | 1 → 3 |
| B | Empty | Empty, chord still held | 0 → 0 |
| C | C4 off then C4 on at the same time | Release all three, then start all three again | 2 → 6 |
| D | C4 off | Release all three | 1 → 3 |

Move the window boundary to just before the retrigger pair. Compare the ordered results. A single final gate value would miss the second strike. Give a suppressing filter the same input and check that its declared output carries zero messages.

#### Which instrument does the program play?

Try one ordered output buffer. Each record carries the program's local output number and its MIDI message. Keep supplied timing for passthrough. In a new rig, reuse the same compiled program and change only the patchbay connections.

| Local output chosen by Harmony | Rig A | Rig B |
|---|---|---|
| 1 carries D4 | Glass | External synth |
| 2 carries F♯4 and A4 | Strings | Octave filter → Glass |

The program can emit `[1 D4 on] [2 F♯4 on] [2 A4 on]` in either rig. The numbers identify outputs of this filter. MIDI channel, USB cable and hardware endpoint remain distinct. Compare a single stream against a buffer per output, checking order after the paths rejoin.

**Change the selection while playing.** Leave the cables alone. Try a second program where a control input selects one output for the next chord. Start with a chord on output 1. Replay each row from that same starting point.

| Messages in one window, in order | Expected output from this program |
|---|---|
| Select 2 → C4 off → C4 on | Release the chord on 1, start it on 2 |
| C4 off → C4 on → select 2 | Release the chord on 1, start it on 1. The next attack will use 2. |

The program remembers which **local output** it used. The patchbay delivers each message through that output's current connections. Repeat with output 1 disconnected before C4 off. The program still emits all three releases. No release reaches Glass on the removed cable.

### Use the whole window

**MIDI review Q10 · [The whole window is available](docs/adr/0022-expose-the-whole-window.md).** The program can read the last message before deciding what to emit first. Grouping can be musically significant.

**MIDI review Q11 · [Local values can be shared with DSP](docs/adr/0023-share-local-values-with-dsp.md).** A MIDI filter and a DSP patch on the same device may deliberately use a shared buffer. A write creates no implicit MIDI message.

#### Play three keys. Shape one note.

For this rehearsal, write a filter that emits the highest new attack in each window and remembers which releases to send. It also counts every held input key. Try a version of Glass that gets brighter as the count rises.

```text
                  ┌── G on / off ──┬──► Glass
C E G ──► filter ─┤                └──► recording port
                  └── held count ─────► Glass brightness
```

| Played in successive windows | Filter's note output | Shared count | What to listen for |
|---|---|---:|---|
| Press C4, E4, G4 together | G4 on | 3 | One bright G |
| Release C4 | — | 2 | G darkens |
| Release E4 | — | 1 | G darkens again |
| Release G4 | G4 off | 0 | The release tail |

The take contains two messages. Repeat with the filter also emitting the four count changes to the recording port. Expect six messages. Keep Glass reading the shared value in both runs. The [Glass example](examples/ensemble.rack) uses a shared tremolo signal and a Colour parameter. [Highest](examples/highest.rack) demonstrates the held count on a local FM chime.

**Move one boundary.** Give the same program the same timed attacks in two groups, `[C E] [G]`. It should emit E then G. The single group `[C E G]` should produce only G. Repeat both groupings with passthrough. Both runs must deliver all three attacks and their releases in order.

For independent replay, keep window boundaries, input order, starting state and observed shared reads alongside the workbench trace. Compare a simulated DSP reader with the expected score. Measure the first read that sees each write and the first audible change separately. The MIDI take keeps its usual meaning.

### Run with no incoming notes

| MIDI review | Direction for the Pico |
|---|---|
| Q12 · Choosing a window | Custom durations are appealing but may be too costly. Start with one regular interval for the experiment. A program can remember attacks across windows. Leave independent schedules per patch open. |
| Q13 · The first instant of G | Use [ordinary execution order](docs/adr/0023-share-local-values-with-dsp.md). Show the author which core runs each part and in what order. When MSP writes the held count and DSP reads next on that core, the value is already there. Skip any special wait for the attack. |
| Q14 · Silent keyboard | [An empty window can produce MIDI](docs/adr/0022-expose-the-whole-window.md#no-incoming-messages). A program can read Pulse and emit a CC while its MIDI input count is zero. Silence at the input can produce either silence or music at the output. |

For the first test, let MSP read the last value of Pulse, then let DSP advance Pulse. On the next pass MSP sees the updated value. With no keys pressed, compare a passthrough filter against a program that sends only changes in the controller value. Trace the reads, MIDI output and actual deliveries. This test can use a simulated Pulse.

### Play the bass with your voice

**Agreed capability.** See the [mixed output decision](docs/adr/0024-allow-a-patch-to-emit-audio-and-midi.md). Give an author the option of writing one patch that reads audio, MIDI and shared values together and emits both audio and MIDI. Here is a proposed rehearsal.

```text
Mic · “da … DA”  ─┐                 ┌─► voice with tremolo
Keys · hold C4   ─┼─► one patch ────┼─► C2 on/off for each syllable
Shared Pulse     ─┘                 └─► CC74 follows vocal level
```

Press C4 in an earlier window. Sing twice with a gap, then release the key. Use the same envelope follower to shape the voice, trigger the bass and move CC74. Pulse supplies tremolo. Expect two C2 attacks, two releases and a higher controller peak on the louder syllable. No new key messages arrive during either syllable. Try a short burst whose attack and release both occur within one block. The final level alone would hide the hit.

**Q45 · A hit shorter than one tick.** Send both events in the same batch. The receiving instrument can process both before producing a single sample, so the hit may be silent. Compare with a minimum gate duration written in the Vocal Bass assembly. Check the two MIDI traces and listen to the result. The VM never stretches a note automatically.

| What could be shared | Smallest experiment |
|---|---|
| One assembly program | Read the key selection, follow the audio level once and use that result for both outputs. A patch can append messages as crossings occur and let the host dispatch them after processing. |
| One patchbay | Try binding a producer's output buffer directly to a compatible local input. Audio supplies consecutive frames, MIDI supplies ordered records and a count, and a shared control retains its value. Let the program perform the conversion from sound to notes. |
| One runtime | Compare that program with separate MSP and DSP programs on the same core, using the same inputs and expected performance. Also measure a MIDI-only program and an audio-only program to find the cost of unused capabilities. |

**Existing evidence.** [Sidechain](examples/sidechain.dsp) follows a signal's level. [Prism](examples/prism.rack#L28-L95) combines block, sample and postblock work in one part. The [rack](include/dsp/rack.hpp#L51-L95) receives events privately. The [USB engine](../usb-descriptors/src/engine.hpp#L6-L22) accepts MIDI and returns audio. The [new mixed patch](examples/vocal.rack) uses incoming records and returns generated ones.

**First comparison.** Let the audio frames drive the sample phase. Keep MIDI counts independent. A patch can notice two threshold crossings within a block and write both events in order. Keep [routing outside the audio instruction loop](docs/adr/0006-direct-register-operands.md) and measure when the destination actually receives them. A local connection with one writer and one reader is the simplest case. Test merging MIDI streams and mixing audio separately.

**Pico check.** Try a 1 ms processing tick, 48 audio frames at 48 kHz. Compare the USB example's existing 64 frames, about 1.33 ms. Use prerecorded or generated syllables for repeatable comparison. Count RAM, copies, peak event capacity, longest block, missed audio deadlines and actual MIDI delivery delay. Exercise a full output buffer during a release. Report board timings only when measured.

### Can one VM process both audio and MIDI?

**Before named ports, a silent program still reserved audio memory.** [Orbit](examples/modulator.rack) writes modulation into B2[0]. Its part is muted, yet the [default audio layout](include/dsp/program.hpp) still reserves [one output of 256 samples](src/vm.cpp#L43-L46). Compare that baseline with a version declaring no signal ports. Check the sequence of shared writes as well as the storage cost.

**First candidate for the experiment.** Let the host collect messages, present bounded buffers, run the existing DSP program flow and dispatch the records the program wrote. Keep the program responsible for the musical work. Start with an ordinary block program that reads a count, walks event records and writes its own output count. The input and output buffers may have different capacities. Each also has a separate count of valid records for this window.

```text
           collect a short window         run one filter           deliver
inputs ──► [ordered input records] ──► DSP-VM program ──► [ordered output records] ──► patchbay
                                          ↕
                                    persistent state
```

| What the original DSP code provided | What to verify for MIDI |
|---|---|
| [Block and sample execution](src/vm.cpp#L248-L289) with [integer operations, branches and indexed access](src/vm.cpp#L451-L564) | Try a loop inside the block entry point. For MIDI alone, also test running the sample step over populated records only. Both candidates must make the whole input window available before the first output. |
| [Declared buffers with individual sizes](src/program.cpp#L347-L364) and [persistent state](src/vm.cpp#L78-L108) | Use separate read and write positions. Check input count, output capacity, output count and retained gate state across empty windows. |
| [Audio reads and writes](src/vm.cpp#L565-L573) both use the current frame. [SIZE](src/vm.cpp#L666-L671) reports frames. | Establish how a program can write three records for a single input using general buffers. A frame count alone cannot describe this result. |
| [Program validation](src/program.cpp#L181-L189) allows zero audio inputs and requires at least one audio output channel. [Preparation](src/vm.cpp#L225-L239) requires a positive frame count and [execution cost](src/vm.cpp#L290-L297) is bounded using that count. | Keep the event count independent of the frame count. Verify output from Pulse with zero input messages. Measure idle cost, audio layout overhead and the effect of the frame budget on bursts. |
| [Buffer cells depend on the numeric profile](include/dsp/numeric.hpp#L12-L23). [Stores check finite values](src/vm.cpp#L554-L562) and the [audio path scales and clips samples](src/vm.cpp#L702-L717). | Verify exact round trips for message bytes, ports, counts and times. Include high bits and zeroes. Charge any packing and copying to the candidate being measured. |
| The [rack receives a separate list of timed events](src/rack.cpp#L185-L201) and [applies them in order](src/rack.cpp#L274-L289). | That list feeds the instrument host. The filter experiment must expose records to the program and consume its emitted records. Today's rack already playing MIDI proves only the instrument side. |

Try the unchanged instruction set first. If a concrete limitation appears, compare the smallest change that addresses it against that baseline. Record the exact input that exposed the problem. Keep the [existing audio program model](docs/adr/0006-direct-register-operands.md) intact. Check whether one runtime can serve different workloads efficiently before considering separate schedules.

**Measure the cost of a chain.** Pass one collected window through successive filters in the same service cycle. Check for additional waits at each hop. Measure end-to-end delay, jitter and ordering through several stages, including a direct path that rejoins a processed one. Exercise explicit feedback separately.

### What survives from the first design?

Jill sketched a language of rules and compact records. The same [design notes](https://github.com/NevynIt/miniMIDI/blob/d8b836085acdf8d169fd01c2e44308ce8b9cfe49/src/miniMIDI.md) appear in the earlier snapshot and in [src v0](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md). Use these ideas to test what authors can express in the shared assembly. Binary compatibility with the sketch remains outside the decisions made so far.

| Earlier evidence | Question for the experiment |
|---|---|
| [Human-readable rules compiled on a PC](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md#L27-L36) and [record layouts](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/data_types.h#L22-L49) | A rule has three 16-bit fields. A match has two. A transformation has four bytes. How compact is the equivalent behaviour in DSP assembly? |
| [Every matching rule fires](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md#L77-L107). Matches can inspect event fields and status variables scoped by port, cable, channel, message and key. | Can two inputs share harmony state while the filter remembers each playing key separately? What happens when one rule updates a variable another reads? |
| [Transformations](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md#L108-L118) describe a target and operator, options and two parameter bytes. Operators include arithmetic, curves, table lookups and register access. A port can itself be a target. | Try expressing port selection through a filter's own outputs. Test the same program in two different rigs. Preserve the ability to chain transformations and inspect their intermediate values. |
| [Active notes](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/data_types.h#L56-L71) were listed per sequencer slot with port, cable, channel and pitch. The [notes on looping](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md#L46-L52) describe releasing sent notes at Stop. | Apply that insight to a filter with a held input. Distinguish the old sequencer bookkeeping from the test of changing the authored chord during a gate. |
| [Return paths](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/miniMIDI.md#L5-L15) allow creative loops and anticipate deadlock. | Exercise a return path that terminates musically, then a runaway loop. Check the fate of an unrelated note release. |

[USB input](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/midi.cpp#L8-L12) handed packets to [an empty message handler](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/process_msg.cpp). [Command handling](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/process_cmd.cpp) and [sequence execution](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src%20v0/sequencer.cpp) were unfinished. The later [package and assembly sketch](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/todo.md#L45-L79) suggests authoring tools. The sources reviewed leave the complete MIDI grammar, encoding details and runtime semantics to develop.

### Independent experiment

**For the VM extension review.** Recover the [original](#what-survives-from-the-first-design) rules, matching, state variables, channel, pitch and velocity transformations, table operations, output selection, control actions and ruleset changes as musical tests. Inspect MIDI and USB input examples and the later [USB MIDI placeholder](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_MIDI.cpp). Keep endpoint, cable, channel and program port distinct. Exercise scheduling hooks using a simulated timing service.

1. Author the entire harmonizer. Compare its output against a small independent native filter. Replay passthrough, suppression, a rule change while held, [overlapping chords](#two-keys-one-shared-note), a retrigger at a window edge, a second filter and selection between two local ports. Capture the input bytes, output records and private state separately.
2. Run an autonomous MIDI source, a MIDI-only filter and a sink with zero signal outputs. Give the sink an observable action such as a call to a test counter. Compare zero declared inputs with a declared input receiving zero events. Distinguish a chord on one output from notes split across ports. As a separate runtime test, try an autonomous writer that updates a shared cell with zero public signal inputs and outputs. Measure whether it runs without a cable. It needs no matrix cell.
3. Try the highest-note, idle Pulse and mixed voice-to-bass scores above. Simulate neighbouring ports and the clock. Vary window size, load and output capacity. Fill the output buffer during a chord and during a release. Show overflow, remaining state and any lost events.
4. Compare native C++ and WebAssembly traces. In a workbench, edit and step the program, inspect both buffers and trace why each message appeared. Use Playwright to repeat edits. Show which message classes and actions work.

Prototype alternatives an experiment can settle. Start with the unchanged VM, compare with the native filter and measure the smallest necessary extensions. Report order, event fidelity, timing, worst execution time, idle work, code size and peak RAM. Separate host results from measurements on each Pico. Recommend from the results and reserve musical preferences for Jill.
