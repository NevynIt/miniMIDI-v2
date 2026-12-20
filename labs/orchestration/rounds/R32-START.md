# Jill’s starting point for the standalone rig

20 December 2026 · Ideas for the [team review](STANDALONE.md#review-record). The test is what Jill can do at the keys with the computer left behind. The [companion guide draft](R32-GUIDE.html) sketches a first song, pin reservations and checks. Challenge its assumptions.

## One project, different setups

- Take a WeAct Studio RP2350B Core Board and a powered USB hub to an APC Key 25 mk2, Yamaha P-85, Arturia MicroFreak and Novation Circuit Tracks. Include USB storage or a card reader and a USB sound card. Account for the P-85’s DIN MIDI adapter and actual audio inputs and outputs. A second miniMIDI Zero can appear on the hub as a USB instrument.
- Use the same software with a target build for each board. A stock RP2350 should play on its own. Add local microSD for samples and possibly long tape loops. Would a second card buy anything? Discover what is fitted at boot and keep the playable parts of the project when extras go missing.
- Try a breadboard RP2040-Zero peer discovered over I²C with audio over TDM. One board could host the hub while the other connects to a computer. Compare both assignments and an independent Zero. Distinguish a peer connected this way from a USB instrument. Keep one owner for each signal and clock.
- Default to USB device. Consider a boot jumper across adjacent pins to request host mode and a solderless way to try it. Check the [WeAct pinout and schematic](https://github.com/WeActStudio/WeActStudio.RP2350BCoreBoard/tree/main/HDK), actual power path, maintenance and recovery. The optional PSRAM footprint is unverified.
- Jill plans to solder both 2×15 headers on one WeAct board and use short leads to a breadboard. Keep a bare USB baseline. Candidates for review include KEY on GP23, a reserved role input on GP27, SPI1 on GP10–13, I²C1 on GP2–3 and TDM on GP4–5 and GP8–9. Verify both board profiles before wiring. A role request alone cannot provide upstream VBUS.
- The current USB host configuration allows six non-hub devices. The full USB list has seven. Compare moving storage to SPI or the peer to I²C/TDM with increasing host capacity. Test MIDI traffic, audio deadlines and actual hub topology together.

## The APC is the main interface

Play drums on pads and switch pages while notes are held. Patch MIDI and available audio separately. Keep the existing sequencer, patterns and mixer surfaces. Use the eight knobs for live mixing, one page per loaded instrument, effect choice and parameter editing by channel. Make the current target, applied state, unavailable features and Panic obvious.

## Possible experiments for the discussion

These are questions for the team and Jill. No rounds have been assigned.

| Question | Evidence to bring | What the answer changes |
|---|---|---|
| Can the bare WeAct start from cold with Jill’s hub, handle six or seven devices and get back to maintenance? | R19, R20, R29 and the actual cable, CC and VBUS arrangement. Measure MIDI and USB audio together with a busy drive. | Whether the first set can stay USB-only, where to put storage and whether the Zero should host. |
| Can Jill finish eight bars without the browser or a printed legend? | R31 layouts, R06 route edits, R24 take recall. Change pages under a sustained chord, select an effect and recover with the APC missing. | Which shifted pages belong on stage and whether a small display earns its pins. |
| Can one card feed samples and tape at once? | R13 read tails, R14 streaming, R15 simulation, R34 files, R35 and R36 pool costs. Test disposable media separately from the library. | Number of cards, preload and buffer sizes, maximum simultaneous voices and effects. |
| What does the Zero add to the same song? | R02 physical link, R19 USB instrument, R28 placement. Compare one board with a USB synth and with a wired peer. Check clock drift and loss of the PC or peer. | Whether to add a peer, which board faces the computer and where to mix the audio. |

## Review questions

What would you put in the first playable set, what could break under combined load, and what experiment would change that choice? Include evidence and a short companion-guide exercise with an observable result. A player should be able to check each setup, try each feature, then recover from a missing peripheral without a computer.

USB Descriptors leads integration. The coordinator will circulate one proposed design to all labs for review, then interview Jill before any new experiments or build.
