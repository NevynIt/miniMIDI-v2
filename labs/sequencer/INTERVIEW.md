# Sequencer · Catch the riff

**Scope interview with Jill** · [Full experiment](BRIEF.md) · [Playing scenarios](SCOPE.md) · [Vocabulary](../orchestration/GLOSSARY.md)

**Play on the P-85. Catch the bass line after the fact. Add a reply. Move one bass hit on the APC. Undo the reply.** The bass keeps its edit, the rest keeps its timing, and the laptop can stay closed.

[Listen to 19 seconds of Atlas on Prism](fixtures/atlas-prism.mp3) · [Inspect the original event times](fixtures/atlas-prism.csv)

![Atlas, then Prism, then eight higher notes over Prism, then the original phrase alone](fixtures/atlas-prism.png)

The [listening example](fixtures/README.md) uses a prepared score. At 9.6 s a second part enters. At 14.4 s it disappears. The lab should let a player do this live.

## What makes the experiment convincing

| Question | Approach |
|---|---|
| What would a professional check? | Change one thing mid-performance and account for everything else. Listen for a doubled attack, a flattened groove or a bass edit lost when the player removes the reply. |
| Where do we start? | Jill's [original engine and callback queue](BRIEF.md#original-work), the ordered events at the recording port, the player's actions, clock changes, handoff times and rendered samples. Keep raw inputs alongside the edited performance. |
| How do we investigate? | Replay the same gestures against a virtual clock in native C++ and WebAssembly. Compare the direct C++ caller with a second controller. Step through releases, launches and cancellations in the workbench. Listen blind to alternate edits and measure the event offsets. |
| What independently checks the result? | A hand-scored event list, the [Atlas reference](fixtures/README.md#what-to-replay), and a recorded output trace. Compare to the expected music before comparing builds. Measure memory, queue peaks, lateness and missed deadlines on each tested target. |

## Rewritten prompt for scope review

> Complete the [full sequencer experiment](BRIEF.md#full-experiment) around a performance Jill can change while it plays. Build one headless C++ engine with a stable musical interface. Run a live arp before any song starts. Recover, overdub, step-edit, undo and arrange the same material. Demonstrate fixed loops, a free first take that sets the pulse, shared beats with unequal lengths, and independent drift. Keep the rig playing across controller changes.
>
> Use simulated neighbours so the lab stands alone. Exercise the real engine in a native replay and a browser workbench. Make the first interaction playable on both stock Pico boards under the [lab delivery guidance](../AGENTS.md#what-every-lab-must-deliver). Separate desktop comparisons, UF2 build checks and physical measurements.
>
> Prefer familiar sequencer and drum machine behaviour. Where instruments disagree, use the closest playing situation. Explain any departure through a musical consequence the player can hear or control. Prototype each choice an experiment can settle. Compare results on the same score, explain the failures and recommend the option the evidence supports. Bring choices about what the musician hears, keeps and controls to Jill. Keep implementation on hold until scope is confirmed.

## Already settled

| Situation | Expected behaviour |
|---|---|
| [Q1 · Recording](../orchestration/REVIEW.md#first-round-with-jill) | One recorder listens to one port. Keep every arriving event in order. The Patchbay routes one source or many, normally processed or optionally original. A direct parameter write alone adds nothing to the take. Monitoring uses its own route. |
| One engine, several ports | Record and command inputs, playback and automation outputs, live arp and timed effects share one advancing engine. Recording a transformed copy for a later pass needs no immediate feedback. An explicit Patchbay Return adds one processing tick. |
| Normal Stop | Cancel fresh steps still in the sequencer. An accepted event can sound later. Emit the releases and note echoes owed by earlier hits. Leave applied controls and sound tails alone. |
| Cable change | An edit generates zero MIDI. Later emissions follow current connections. A recording route removed between attack and release leaves the attack alone in the take. [Playback preserves the gap](docs/adr/0002-replay-the-events-as-recorded.md). |
| Other owners | Patchbay connects ports. DSP-VM handles programmable MIDI transformations, synthesis and audio effects. Surfaces own gestures, Learn and panel policy. The sequencer can cue a separate audio looper. Lua and other callers can leave while the performance continues. |

## Round 1 · Jill's answers

| Decision | Playing experience |
|---|---|
| Q2 · Tracks | One active pattern per track. Stack overdubs inside it. Use a second track for two independent patterns sounding together. |
| Q3 · Retrospective capture | Keep the last two completed bars by default. On beat two of bar five, capture bars three and four. |
| Q4 · Free first take | Closing the loop starts an immediate repeat at the played duration. Choose the beat count while it plays. |
| Q5 · Undo | One uninterrupted overdub across three passes is one undo action. Preserve separate edits to the bass. |
| Q6 · Live edits | Move a hit from beat four to beat three while beat two plays. Hear it on beat three of this pass if it has yet to be handed off. |
| Q7 · Literal playback | [Replay the events that actually arrived](docs/adr/0002-replay-the-events-as-recorded.md). A missing release stays missing. The glitch can be part of the music. |

## Round 2 · Jill's answers

| Decision | Playing experience |
|---|---|
| Q8 · Pattern launch | Select B midway through the first bar of a four-bar A. By default B starts from its beginning at the next bar. |
| Q9 · Capture and launch | On an empty track with the clock running, the [default Capture gesture](#q9--capture-and-launch) keeps the last two completed bars and launches the phrase at the next bar. The headless API exposes Capture and Launch separately. [Q20](#round-4--familiar-controls) covers a playing pattern. |
| Q10 · Clock | A free loop keeps its original period when a shared clock appears. The player explicitly requests sync. |
| Q11 · Layering | While overdubbing, hear each pass underneath the next. |
| Q12 · Choosing a pass | [Mute or unmute one recorded pass](docs/adr/0003-keep-overdub-passes-addressable.md) from any capable controller. The headless engine retains the grouping and mute state. |
| Q13 · Moving a hit backwards | During beat two, move a pending kick from four to one. Drop the pending four. The new one plays on the next pass. |
| Q14 · Deliberate glitches | Offer individual Note On and Note Off events for deliberate editing alongside ordinary notes. |

### Q9 · Capture and launch

Drums are running. Play bass on the P-85 during bars three and four. During bar five, press Capture on an empty track. With the default gesture, lift your hands and play a melody over the bass from bar six. A caller can also capture the same two bars and launch them later.

| What the bass track does | Bar 5 | Bar 6 | Bar 7 |
|---|---|---|---|
| Capture and launch (default gesture) | Keep the phrase and queue it | Replay bar 3 | Replay bar 4 |
| Capture only | Keep the phrase | Silent | Silent until launched |

Capture determines the material. Launch determines when it plays. A controller can combine them into one gesture. Closing a free first loop still starts it immediately under Q4.

## Round 3 · Arranging

After the [comparison with familiar instruments](docs/hardware-notes.md), Q16–19 remain the working choices. Jill replaced Q15 with Q20. Each example assumes the relevant patterns and space are available.

| Decision | Playing experience |
|---|---|
| Q15 · Superseded by [Q20](#round-4--familiar-controls) | The original proposal automatically chose a free slot B. That would drop the kick in the listening example. B is now an explicit choice. |
| Q16 · Change of mind | Queue B and then C for the same track and downbeat. C replaces B. Use an explicit chain to play both. |
| Q17 · Scenes | Choose launch, continue or stop per track. Start new drums, leave the seven-beat bass running in phase and stop the lead. |
| Q18 · Shared patterns | Editing the same bass pattern affects every scene using it. Duplicate the pattern for an independent variation. |
| Q19 · Explicit sync | Leave a free loop alone until the player requests sync. Eight beats in 4.8 seconds become eight beats in four seconds at 120 BPM. A hit 12 ms late becomes 10 ms late. |

## Round 4 · Familiar controls

[Hear the two Capture choices in 21 seconds](fixtures/catch-the-hats.mp3) · [Read the comparisons](docs/hardware-notes.md)

The kick loops on A. The recording port hears only your hats. Play for two bars, lift your hands and press Capture in the third. The fourth bar starts a fresh lap of A unless B takes over. The two examples use the same prepared score at 120 BPM.

| What the player chose | Play live | Capture | Next downbeat |
|---|---|---|---|
| Empty B | Kick + hats | Kick | **0:06 · Hats alone**. A stays available. |
| Playing A | Kick + hats | Kick | **0:17 · Kick + hats**. Undo removes the hats. |

**Jill confirmed all three defaults.**

| Decision | Playing experience |
|---|---|
| Q20 · Capture during playback | Add one undoable layer to playing pattern A by default. Choose an empty B to get the hats alone next bar. If A is shared, both scenes hear its edit under Q18. |
| Q21 · Scene launch | Use the next shared bar, even if track one loops every seven beats. A track marked Continue keeps its place. |
| Q22 · Pattern chain | Play every pattern in full, then repeat the chain. A two-bar groove followed by a one-bar fill lasts three bars. A manual launch still uses Q8. |

The [headless interface rehearsal](SCOPE.md#capture-from-one-controller-and-launch-from-another) separates the caller's choice of destination from the one routed recording input. The kick reaches that input only if someone routes it there.

## Round 5 · Playing against the clock

**Jill confirmed all four defaults.** See the [instrument comparisons](docs/hardware-notes.md#playing-against-the-clock).

| Decision | Playing experience |
|---|---|
| Q23 · Two bars into one | A repeats every bar. Play hats on one lap and a clap on the next, then Capture. Keep A one bar long. Put each event where it fell in its lap. Hear both parts every bar, mute either pass or undo the pair. Choosing empty B preserves the two bars in succession. |
| Q24 · Joining the band | A free eight-beat bass loop is halfway through a lap when you press Sync. Let it play until the next shared bar, then start the bass at beat one at the shared tempo. The current lap can be cut short. Honour releases and echoes already owed. |
| Q25 · Entering with the arp | With playback stopped, the first chord sounds its first arp note immediately without starting a song. With drums playing, join on the next arp step. An eighth-note arp waits for an eighth-note boundary. Only the generated notes follow this timing. |
| Q26 · Losing the clock | If MIDI clock pulses disappear mid-jam, keep the groove going at the last steady tempo and tell controllers that sync was lost. A received Stop still invokes the agreed Stop behaviour. The rig can drift away from the other board. |

## Round 6 · When the clock comes back

**Jill confirmed both decisions.** In this example the drummer changes tempo while the clock is absent. When the pulses return the Pico is one beat behind. Even with the tempos equal again, [the pulses alone cannot identify beat one](docs/hardware-notes.md#when-the-clock-comes-back).

```text
                  Same tempo     Player marks one
Drum machine      1  2  3  4  │  1  2  3  4
Pico              4  1  2  3  │  1  2  3  4
```

| Decision | Playing experience |
|---|---|
| Q27 · Follow the returning tempo | Once the selected clock is steady again, ease back to its tempo. Keep the current position, overdub and queued changes. Never replay missed beats in a burst. If the player pressed Stop, stay stopped. |
| Q28 · This is one | The player can mark beat one now, ending the current bar early. Start a new shared bar immediately. Restart only parts chosen for launch. Continue tracks keep their place and independent loops keep drifting. |

Q24 brings one free loop onto an existing shared bar. Q28 lets the player set that bar at any time. The headless sequencer accepts the cue and each surface chooses its gesture. Explicit transport and song position messages remain separate from clock pulses.

**Priority.** One simple clock interruption in a simulated performance is enough for the lab. Jill wants to revisit cable failures only if they cause a real problem during play.

## Reference checks for later development

- **Capture and launch.** On an empty track with a running clock, capture bars three and four in bar five. Compare the default gesture with separate Capture and Launch requests for the same boundary. Both should deliver the same events starting on bar six, even after the caller disconnects. Capture alone keeps identical material and emits no playback.
- **Two laps into one.** With a one-bar A, capture hats and clap from successive laps. Check one-bar playback, individual pass mutes and a single undo. Send the same history to empty B and check two bars in order.
- **Sync and arp.** Request Sync midway through a drifting bass lap. Check the first hit on the next shared bar and the releases owed by the old lap. Try the same held chord with the transport stopped and between two running arp steps. Check immediate entry in the first case and the next step in the second.
- **Keep the beat.** Pause the external pulses during an overdub and resume at a new tempo. Listen for uninterrupted playback without a restart or catch-up burst. Mark beat one to bring in the drums while a seven-beat bass continues.
- **Capture over A.** Run the [hats example](fixtures/catch-the-hats.mp3) twice with identical routed inputs. Check for one kick per original hit when layering onto A. Undo from another controller and verify that both scenes using A lose only the hats. Target empty B and verify that A remains intact and B contains hats alone.
- **Arranging.** Queue B and then C for the same downbeat from different controllers. Check that the first caller can see the replacement. Start a seven-beat bass on beat one of a 4/4 bar. Queue a scene during that bar. At the next downbeat, change drums and stop the lead while the bass plays its fifth beat. Compare the bass event times against an uninterrupted pass.
- **Manual launch and chain.** Tap B during bar one of a two-bar A. Expect B on bar two. Start the chain A then B with the same one-bar B. Expect the starts of A at bars one and four and B at bar three. Repeat after closing the controller.
- **Literal playback.** Give the recording port a single C attack. Replay three passes into an event log. Expect three attacks and zero releases. The sound depends on the instrument. Repeat with a recorded release and check its actual position.
- **Feel.** The high note at frame 259,776 arrives 576 frames after its grid line at 48 kHz. Keep those 12 ms after moving a different note. Undo the high part and compare the surviving bass with the edited bass.
- **Order.** Replay the [seven events](../orchestration/BUFFERS.md#one-block-three-writers). At frame 24, release then attack. In 48-frame windows the final release at frame 48 belongs at offset zero of the second window. Compare against 64-frame windows. The tick duration remains experimental.
- **Musical time.** Schedule an arp step at offset 12 and a chord change at 36. The earlier step must use the earlier chord. Log when the destination accepts each event and separately when it sounds.
- **Stop and repatch.** Keep the recorder connected. Send one attack and trigger two echoes. Stop before any release or echo goes out. Leave the instrument connected, disconnect it, then repeat with a replacement. The recorder gets the same six events each run. Only the instrument deliveries differ.
