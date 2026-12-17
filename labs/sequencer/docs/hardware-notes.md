# What feels familiar on a sequencer?

**[Scope interview](../INTERVIEW.md#round-3--arranging) · [Hear the two outcomes](../fixtures/catch-the-hats.mp3) · [Confirmed defaults](../INTERVIEW.md#round-4--familiar-controls) · [Clock decisions](../INTERVIEW.md#round-6--when-the-clock-comes-back)**

Manufacturer manuals describe gestures. They give us precedents for miniMIDI, without measuring how common a preference is or how the machines behave under load. The audio is a prepared comparison. We have not tested these gestures on physical units.

| What the player does | miniMIDI working defaults |
|---|---|
| Catches a riff on a playing track | Add one undoable layer to the playing pattern unless the player chooses an empty slot. |
| Taps another pattern | Show it as queued. Keep the agreed next-bar launch from step one. |
| Queues B, then C | Play C. An explicit chain is how you ask for both. |
| Launches a scene | Use the shared bar. Let an uneven bass line carry on untouched. |
| Changes a pattern two scenes use | Both hear the edit. Duplicate first for a variation. |
| Syncs a free loop | Keep its beat count and the relative timing of every hit. |

## Q20 · Catching a phrase while A plays

**The kick is already looping. Only the live hats reach the recorder.** Each example has two bars of playing, then one bar of kick while the player presses Capture. The repeat starts at the next downbeat.

| [Listen at 120 BPM](../fixtures/catch-the-hats.mp3) | What plays next | What changes |
|---|---|---|
| 0:06 · Capture into empty B | Hats only | B takes over. A stays intact. |
| 0:17 · Capture into playing A | Kick and hats | The hats become one undoable layer. Other scenes using A hear them too. |

**Akai Force** lets the player choose an empty clip slot for recently played MIDI. The instructions leave automatic slot selection, the capture window and automatic launch unspecified. [Force v3.7, p. 91](https://cdn.inmusicbrands.com/Software/37/Force%20-%20User%20Guide%20-%20v3.7.pdf#page=91)

**Ableton Move** uses the selected destination. A player can capture into an empty slot or overdub notes and automation into a focused clip. **Live** likewise adds captured notes to a playing clip. [Move §14.3](https://www.ableton.com/en/move/manual/#capturing-notes-and-automation) · [Live §20.10](https://www.ableton.com/en/live-manual/12/recording-new-clips/#capturing-midi)

**Why Jill changed Q15.** Automatically choosing B could drop the kick while the player is building a beat. Targeting A by default keeps that groove going. Choosing B deliberately still makes a breakdown in one move. For a variation that keeps the kick and spares other scenes, duplicate A first.

**Keep Q3 and Q9.** Live infers a phrase, and Move can use the first note as its start. Two completed bars give our screenless player a predictable window, including pickups and rests within it. Keep the next-bar launch for a new phrase separate from saving it. Those details are miniMIDI choices.

## Q8 · When B starts and where it starts

Imagine A lasts two bars and you tap B on beat two of bar one.

| Instrument and gesture | Bar one | Bar two | Bar three |
|---|---|---|---|
| [Circuit Tracks · Patterns](https://userguides.novationmusic.com/hc/en-gb/articles/26207128061458-Using-Circuit-Tracks-Synths-MIDI-Tracks-and-Drums), ordinary tap | A, B flashes | Finish A | Start B |
| [Move §17.1.2](https://www.ableton.com/en/move/manual/#launching-clips-and-playing-scenes), running transport | A, B queued | Start B | B continues or loops |

Circuit also offers an immediate switch with Shift that keeps the corresponding step. The [Roland TR-8S, p. 9](https://static.roland.com/assets/media/pdf/TR-8S_eng03_W.pdf#page=9) blinks the pending pad and changes at the return to step one. A pending choice should be visible to any miniMIDI controller. The surface chooses how to show it.

On **Akai Force**, set launch quantization to one bar and cue B during bar one of A. On the next downbeat, B starts at its beginning with Legato off, or at its own bar two with Legato on. [Force v3.5, p. 319](https://cdn.inmusicbrands.com/Software/Force%20-%20User%20Guide%20-%20v3.5.pdf#page=319)

On **Elektron Digitakt II**, a pattern covers all tracks. By default a four-bar A finishes bar four before B starts. In Per Track mode, Change sets the wait for the whole pattern. A chain explicitly schedules several patterns in order. [Digitakt II OS 1.17, pp. 40–41](https://www.elektron.se/media/2026/10/Digitakt-2-User-Manual_ENG_OS1.17_260930.pdf#page=40) and [p. 46](https://www.elektron.se/media/2026/10/Digitakt-2-User-Manual_ENG_OS1.17_260930.pdf#page=46)

**Why keep Q8?** A manual launch at the next bar gives the player one downbeat to aim for across tracks of different lengths. Starting at the top lets a fill land with its opening hit. An explicit chain can still let the entire phrase finish.

## Q16 · Pressing B then C

On **Akai MPC5000**, pressing B then C before A ends sends A straight to C. In Next Seq mode the player can revise the pending selection until A ends or cancel it with Clear. The whole sequence changes at A’s end by default. Next Bar moves the switch to the next downbeat and Sudden switches immediately. The manual leaves replacement after arming Next Bar unspecified. [MPC5000 v2.00, pp. 84–85](https://cdn.inmusicbrands.com/akai/mpc5000/mpc5000_reference_manual_v2.00_00.pdf_91c05a35d098ada3f17fceae5362d8ba.pdf#page=98)

## Q17 · Changing drums while bass continues

**Live** gives a direct example. In one scene row, put a clip on drums, remove the stop button from an empty bass slot and leave the lead slot's stop button in place. The bass keeps going. Each track can play one clip at a time. [Live Session View §§7.2 and 7.4.2](https://www.ableton.com/en/live-manual/12/session-view/#removing-clip-stop-buttons)

**Force** can exclude a track from scene launches so a long part keeps playing. Exclusion is a track setting. A separate Clip Stop command stops one track. These controls leave open whether a single scene can start drums, preserve bass phase and stop the lead. [Force v3.3, p. 376](https://cdn.inmusicbrands.com/akai/Force/330_dsghdfgt/Force%20-%20User%20Guide%20-%20v3.3.pdf#page=376) and [v3.5, pp. 9–10](https://cdn.inmusicbrands.com/Software/Force%20-%20User%20Guide%20-%20v3.5.pdf#page=9)

[Circuit Tracks · Queuing scenes](https://userguides.novationmusic.com/hc/en-gb/articles/26207128061458-Using-Circuit-Tracks-Synths-MIDI-Tracks-and-Drums) waits for the current Track 1 pattern to end. [Roland MC-707, p. 36](https://static.roland.com/assets/media/pdf/MC-707_Reference_eng01_W.pdf#page=36) applies a scene at the next master-clock interval. Q21 uses the shared bar so that shortening Track 1 to seven beats cannot move the whole band's cue.

## Q18 · Editing the bass in two scenes

On **Maschine+**, editing a [shared Pattern](https://docs.native-instruments.com/online-guides/maschine-plus-manual/en/working-with-patterns-and-clips) changes every Scene using it. To vary just the bass, [duplicate its Pattern](https://docs.native-instruments.com/online-guides/maschine-plus-manual/en/working-with-patterns-and-clips#duplicating-a-pattern) into another slot and select that copy in one Scene. [Making a Scene unique](https://docs.native-instruments.com/online-guides/maschine-plus-manual/en/arranging-your-project#making-a-scene-unique) copies all its Patterns.

## Q19 · Keeping the groove at a new tempo

**Digitakt II** stores early and late hits in the pattern and offers separate quantization controls. [Digitakt II OS 1.17, p. 45](https://www.elektron.se/media/2026/10/Digitakt-2-User-Manual_ENG_OS1.17_260930.pdf#page=45) **MPC5000** divides a quarter note into 960 ticks and lets the player change tempo after recording. [MPC5000 v2.00, p. 21](https://cdn.inmusicbrands.com/akai/mpc5000/mpc5000_reference_manual_v2.00_00.pdf_91c05a35d098ada3f17fceae5362d8ba.pdf#page=35) and [p. 30](https://cdn.inmusicbrands.com/akai/mpc5000/mpc5000_reference_manual_v2.00_00.pdf_91c05a35d098ada3f17fceae5362d8ba.pdf#page=44)

[Move §14.3](https://www.ableton.com/en/move/manual/#capturing-notes-and-automation) distinguishes choosing another tempo interpretation at the original speed from changing playback speed manually. The [BOSS RC-505mkII parameter guide, pp. 3–4](https://static.roland.com/assets/media/pdf/RC-505mk2_Parameter_eng02_W.pdf#page=3) separates loop alignment from following tempo. BOSS is an audio looper, so the analogy concerns player controls.

Our [proposed free-loop sync](../INTERVIEW.md#round-3--arranging) scales eight beats from 4.8 to 4 seconds. The [late note in Atlas](../fixtures/README.md#what-to-replay) would fall 10 ms late instead of 12 ms, by the same ratio of 5/6. That is a prediction for the lab. How the loop joins the running beat remains open.

## Q22 · A chain is an intentional sequence

[Circuit Tracks · Pattern chains](https://userguides.novationmusic.com/hc/en-gb/articles/26207128061458-Using-Circuit-Tracks-Synths-MIDI-Tracks-and-Drums) plays patterns in order on one track and repeats the chain, with each pattern contributing its length. Jill chose that musical behaviour for Q22. The hardware's requirement for adjacent pads need not constrain a headless caller.

## Playing against the clock

Jill confirmed the [clock and capture defaults](../INTERVIEW.md#round-5--playing-against-the-clock).

| Gesture | What the manuals establish | Choice for miniMIDI |
|---|---|---|
| Q23 · Two laps of drums | [Live's loop recording](https://www.ableton.com/en/live-manual/12/recording-new-clips/) builds layers on each lap. It also supports Capture into a playing clip. | Capture into A keeps A's length and each pass's timing. One undo removes the captured layer. |
| Q24 · Bring in a drifting bass | [BOSS separates loop alignment and tempo](https://static.roland.com/assets/media/pdf/RC-505mk2_Parameter_eng02_W.pdf#page=3). Matching speed alone can leave two parts out of phase. | Explicit Sync restarts the bass at the next shared bar even if this shortens its current lap. |
| Q25 · Start an arpeggio | [Korg KROME, Key Sync](https://cdn.korg.com/us/support/download/files/24f54255e28f17caced3cd4d1996cbdd.pdf#page=100) offers a fresh start on a key press and beat alignment with a playing song. | Start immediately with the transport stopped. Join on the next arp step during playback. |
| Q26 · Lose the clock cable | [Circuit Tracks](https://userguides.novationmusic.com/hc/en-gb/articles/26207162799506-Mixing-and-performing-on-your-Circuit-Tracks) stops when the external clock disappears. [Bass Station II](https://userguides.novationmusic.com/hc/en-gb/articles/25494313827986-Bass-Station-II-in-detail) keeps its arp moving at the last tempo. | Keep the performance going at the last steady tempo. Tell controllers about the loss. Honour an explicit Stop. |

## When the clock comes back

The [MIDI Association's message summary](https://midi.org/summary-of-midi-1-0-messages) defines 24 identical Timing Clock messages per quarter note. Start, Stop, Continue and Song Position Pointer are separate messages. Continue alone resumes a stopped sequence. A fresh clock pulse carries no information about how many pulses went missing.

**A one-beat offset can be invisible.** At 120 BPM the Pico plays eight beats in four seconds. If the drummer changes to 135 BPM for those four seconds, the drum machine plays nine. When it returns to 120 BPM, the pulses can line up perfectly with the Pico while the drummer is a beat ahead.

[Ableton Live's MIDI sync settings](https://www.ableton.com/en/live-manual/12/synchronizing-with-link-tempo-follower-and-midi/) illustrate two ways a source can supply more information. In Song mode, moving the play position sends a position and Continue. In Pattern mode, Live can send Start at the following bar. Neither cue is guaranteed on a cable reconnect.

Jill chose [automatic tempo recovery and a player-controlled downbeat](../INTERVIEW.md#round-6--when-the-clock-comes-back). The returning pulse can change the tempo while the groove continues. The player can leave that groove alone or mark beat one.

## Where a difference earns its place

- **Keep the take as played.** Circuit's [non-quantised recording and Gate View](https://userguides.novationmusic.com/hc/en-gb/articles/26207128061458-Using-Circuit-Tracks-Synths-MIDI-Tracks-and-Drums) put hits on microsteps and let players edit note lengths live. Give players familiar gates and steps. Keep original event times and [unmatched attacks](adr/0002-replay-the-events-as-recorded.md) so opening the grid preserves Jill's glitches.
- **Keep the useful pass.** [Ableton Live's audio Looper §30.25](https://www.ableton.com/en/live-manual/12/live-audio-effect-reference/#looper) undoes the material added since entering overdub. That is a precedent for one undo across laps. Our extra [per-pass mute](adr/0003-keep-overdub-passes-addressable.md) lets a player lose only the hats while keeping the kick and clap, even after changing controllers.
