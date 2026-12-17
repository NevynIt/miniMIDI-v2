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

**Play one key, hear three. Sing a rhythm, trigger a bass line.** These scores exercise MIDI and audio in the same authoring environment. They describe the next VM investigation. Existing audio programs and the Studio workbench provide the starting point.

| What to explore | First comparison |
|---|---|
| A MIDI effect | [Write all of Harmony](#play-c-hear-d-major), including the releases. Compare its output with an independent native filter. |
| An empty MIDI window | [Follow Pulse](#run-with-no-incoming-notes) and emit CCs while the keyboard is idle. |
| A mixed program | [Follow a voice](#play-the-bass-with-your-voice) once and use its envelope for both sound and notes. |

Start with the existing assembler, interpreter and debugging tools. The program chooses its local outputs. Patchbay connects the ports. A [sequencer](../sequencer/SCOPE.md) can supply musical time and record the result. Test with simulated neighbours. [Measure VM reuse](#can-one-vm-process-both-audio-and-midi) before choosing an implementation.

### Play C. Hear D major.

Play C4. Patch only the harmonizer's output to Glass. Write the program to emit D4, F♯4 and A4.

```text
           input                      output
P-85 ──► [ C4 on  ] ──► Harmony ──► [ D4 on,  F♯4 on,  A4 on  ] ──► Glass
P-85 ──► [ C4 off ] ──► Harmony ──► [ D4 off, F♯4 off, A4 off ] ──► Glass
```

Connect the usual processed source to a recorder to capture three notes. Choose **Before Harmony** to record only the original C. A C major version would emit its own C4, E4 and G4. Every output follows the same rules, including the C4 whose pitch happens to match the input. To hear the original key alongside D major, add an explicit route from Before Harmony or write the program to emit a fourth note.

The input gate lasts from the incoming C4 attack until its release. The program can remember which notes it has emitted across many windows. On the input release it can emit the corresponding releases through the outputs it used. The receiving instrument owns its voices and sound tails.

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
| Ports | The program can choose different outputs for different messages. The patchbay connects those outputs to the rig. A single stream with local port numbers is Jill's proposed representation to test. |

#### A window can contain rests, chords and retriggers

Queue only actual messages. Skip the gaps without closing held gates. A message with a zero data byte still counts. Keep the input port, timing and delivery order available, including two events at the same instant.

| Window | Input buffer | Output buffer for D major | Input → output counts |
|---|---|---|---|
| A | C4 on | Start D4, F♯4, A4 | 1 → 3 |
| B | Empty | Empty, chord still held | 0 → 0 |
| C | C4 off then C4 on at the same time | Release all three, then start all three again | 2 → 6 |
| D | C4 off | Release all three | 1 → 3 |

Move the window boundary to just before the retrigger pair. Compare the ordered results. A single final gate value would miss the second strike. Use an additional suppressing filter to exercise a nonempty input with zero outputs.

#### Which instrument does the program play?

Try one ordered output buffer. Each record can carry its time, the program's local output number and its MIDI message. In a new rig, reuse the same compiled program and change only the patchbay connections.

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

**Q10 · [The whole window is available](docs/adr/0022-expose-the-whole-window.md).** The program can read the last message before deciding what to emit first. Grouping can be musically significant.

**Q11 · [Local values can be shared with DSP](docs/adr/0023-share-local-values-with-dsp.md).** A MIDI filter and a DSP patch on the same device may deliberately use a shared buffer. A write creates no implicit MIDI message.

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

The take contains two messages. Repeat with the filter also emitting the four count changes to the recording port. Expect six messages. Keep Glass reading the shared value in both runs. The current [Glass example](examples/ensemble.rack) uses a shared tremolo signal and a Colour parameter. The held count is a proposed addition for the rehearsal.

**Move one boundary.** Give the same program the same timed attacks in two groups, `[C E] [G]`. It should emit E then G. The single group `[C E G]` should produce only G. Repeat both groupings with passthrough. Both runs must deliver all three attacks and their releases in order.

For independent replay, keep window boundaries, input order, starting state and observed shared reads alongside the workbench trace. Compare a simulated DSP reader with the expected score. Measure the first read that sees each write and the first audible change separately. The MIDI take keeps its usual meaning.

### Run with no incoming notes

| Question | Direction for the Pico |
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

| What could be shared | Smallest experiment |
|---|---|
| One assembly program | Read the key selection, follow the audio level once and use that result for both outputs. A patch can append messages as crossings occur and let the host dispatch them after processing. |
| One patchbay | Try binding a producer's output buffer directly to a compatible local input. Audio supplies consecutive frames, MIDI supplies ordered records and a count, and a shared control retains its value. Let the program perform the conversion from sound to notes. |
| One runtime | Compare that program with separate MSP and DSP programs on the same core, using the same inputs and expected performance. Also measure a MIDI-only program and an audio-only program to find the cost of unused capabilities. |

**Existing evidence.** [Sidechain](examples/sidechain.dsp) follows a signal's level. [Prism](examples/prism.rack#L28-L95) combines block, sample and postblock work in one part. The [rack](include/dsp/rack.hpp#L51-L95) receives events privately. The [USB engine](../usb-descriptors/src/engine.hpp#L6-L22) accepts MIDI and returns audio. The proposed patch needs program access to incoming records and a way to return generated ones.

**First comparison.** Let the audio frames drive the sample phase. Keep MIDI counts independent. A patch can notice two threshold crossings within a block and write both events in order. Keep [routing outside the audio instruction loop](docs/adr/0006-direct-register-operands.md) and measure when the destination actually receives them. A local connection with one writer and one reader is the simplest case. Test merging MIDI streams and mixing audio separately.

**Pico check.** Try a 1 ms processing tick, 48 audio frames at 48 kHz. Compare the USB example's existing 64 frames, about 1.33 ms. Use prerecorded or generated syllables for repeatable comparison. Count RAM, copies, peak event capacity, longest block, missed audio deadlines and actual MIDI delivery delay. Exercise a full output buffer during a release. Report board timings only when measured.

### Can one VM process both audio and MIDI?

**First candidate for the experiment.** Let the host collect messages, present bounded buffers, run the existing DSP program flow and dispatch the records the program wrote. Keep the program responsible for the musical work. Start with an ordinary block program that reads a count, walks event records and writes its own output count. The input and output buffers may have different capacities. Each also has a separate count of valid records for this window.

```text
           collect a short window         run one filter           deliver
inputs ──► [ordered input records] ──► DSP-VM program ──► [ordered output records] ──► patchbay
                                          ↕
                                    persistent state
```

| What the current DSP code provides | What to verify for MIDI |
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

1. Author the entire harmonizer. Compare its output against a small independent native filter. Replay passthrough, suppression, a rule change while held, a retrigger at a window edge, a second filter and selection between two local ports. Capture the input bytes, output records and private state separately.
2. Run an autonomous MIDI source, a MIDI-only filter and a sink with zero signal outputs. Give the sink an observable action such as a call to a test counter. Compare zero declared inputs with a declared input receiving zero events. Distinguish a chord on one output from notes split across ports. As a separate runtime test, try an autonomous writer that updates a shared cell with zero public signal inputs and outputs. Measure whether it runs without a cable. It needs no matrix cell.
3. Try the highest-note, idle Pulse and mixed voice-to-bass scores above. Simulate neighbouring ports and the clock. Vary window size, load and output capacity. Fill the output buffer during a chord and during a release. Show overflow, remaining state and any lost events.
4. Compare native C++ and WebAssembly traces. In a workbench, edit and step the program, inspect both buffers and trace why each message appeared. Use Playwright to repeat edits. Show which message classes and actions work.

Prototype alternatives an experiment can settle. Start with the unchanged VM, compare with the native filter and measure the smallest necessary extensions. Report order, event fidelity, timing, worst execution time, idle work, code size and peak RAM. Separate host results from measurements on each Pico. Recommend from the results and reserve musical preferences for Jill.
