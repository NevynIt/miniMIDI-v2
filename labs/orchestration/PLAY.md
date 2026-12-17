# Make music before opening the editor

**Jill's playing model · 17 December 2026** · [How to run it](GRAPH.md#what-would-run-on-the-pico) · [One processing tick](BUFFERS.md#one-processing-tick) · [Piano controls](../ORCHESTRATION.md#the-piano-can-be-a-control-surface-while-you-play) · [Decisions](docs/adr/)

**Tap one pad. Play the piano. Hear the synth.** The default APC matrix comes from a separate precompiled surface module. Tap once to connect, release the pad and keep playing. Tap again to disconnect. The pad follows the applied route. The keyboard still plays music.

## Grow one performance

These are depths a musician can discover in any order. The player can stay on the first page for a whole gig.

| Depth | What the musician does | What changes on the surface |
|---|---|---|
| 0 · Connect | Plug the APC and external synths into a host-capable rig. Connect the keys to a synth with one pad. | The MIDI page shows available sources and sinks. Each press latches. |
| 1 · Play a sound | Browse the library. Optionally inspect [Twin pluck](../dsp-vm/examples/keys.rack), then assign it to **Synth 2**. Play it from the P-85 and send it to a monitor and the computer. | Synth 2 has a MIDI column and one mono audio slot. A computer sees the rig's USB audio output as a recording input. |
| 2 · Shape a path | Chain processors on either end. Send a keyboard through Harmony, or add reverb to a synth and echo to USB. Configure a MIDI port to another board. | The same pads connect the resulting sources and sinks. A configured TDM send here supplies a MIDI source on the other board. |
| 3 · Add a player | Activate a drone, oscillator, sequence or SD MIDI file player. | A new source appears on the appropriate page. It can produce sound or notes with no fresh input. |
| Build · Open an instrument | Connect native routines and VM programs, edit assembly, nest groups and publish controls. | A complex instrument can still occupy one column. The author chooses which extra ports are public. |

### One instrument, two pages

```text
MIDI     P-85 → Harmony ┬→ Synth 2 · Twin pluck
                        └→ TDM send ⇢ another board's MIDI source

Audio    Synth 2 → Reverb ┬→ Monitor
                          └→ USB 1 → Echo → Computer input
                   Mic ───────┘
```

Choose two cables from the synth's mono output, one to the monitor and one to USB 1. By the [source and sink rule](docs/adr/0003-patch-sources-to-sinks.md), both hear the same reverb. Connect the mic to USB 1 as well. The echo receives their sum once. USB 2 stays untouched. For [stereo](../patchbay/SCOPE.md#wire-the-left-and-right-sides), connect each side independently in the browser. A MIDI filter on the receiving synth sees the merged events from all its players.

**Change one thing at a time.** Select **Before Harmony** for the recorder. Play C. The synth plays the chord while the take contains C. Swap Twin pluck for Glass in the same slot. Compatible cables and the reverb on Synth 2 stay. The instrument's internal effects change with it. For deliberate feedback on either page, connect a [Return pair](GRAPH.md#feedback-you-can-see) with a one-tick delay.

An external synth needs an actual audio return for its sound to appear here. A USB MIDI connection alone supplies no audio. The [USB lab](../usb-descriptors/docs/studio.md) demonstrates computer capture. [Host-capable boards](../../docs/firmware-research/05-hardware-and-processing-nodes.md#board-profiles-and-repeated-hardware) have separate instrument-facing wiring. Qualify the [host and hub](../../firmware/modules/usb_host/README.md) with an APC and several synths, including power, reconnection and panel traffic. The Compact Base has only the computer-facing device port.

### Change only what you choose

| You do this | APC knob 1 sends | What may change |
|---|---|---|
| Load Twin pluck into Synth 2 | CC74 in this example | Twin pluck decides what the message means. |
| Replace just the sound with Glass | Still CC74 | Glass maps it to Colour. Another synth could ignore it. |
| Use a Program Change explicitly set up to select both sound and surface | Whatever the selected APC setup specifies | The sound and the mapping can change together. |

The musician chooses what to combine. The [APC surface](../../firmware/modules/apc_surface/README.md) owns the knob map. A destination can offer bindings and apply its own defaults. The Patchbay simply delivers the configured messages. A preset can recall several choices when its author asks it to. Ordinary edits to a sound leave the surface alone.

**Surface handoff from the interview.** The following questions leave the Patchbay review. They are possible surface behaviours, with no rig-wide defaults implied.

| Former question | Where to test it |
|---|---|
| Q26 · Manual Panic | A surface can invoke an explicit action. Each addressed instrument or player handles the request it supports. A cable edit never invokes it. |
| Q27 · Learn | Test a replacement and a deliberate layer in the assignment editor. Count the resulting messages and active bindings. A display refresh belongs to the surface. Keep it separate from a new gesture. |
| Q28 · Knob recall | A synth change alone keeps the existing surface setup. Compare that with deliberately recalling both. Where a surface stores its assignments belongs to that surface. |

Test the [P-85 wrap](../ORCHESTRATION.md#the-piano-can-be-a-control-surface-while-you-play) on its own surface. Keep the command key out of the take when the modifier lifts first. Keep sending a musical key's release if the player enters control mode before letting go.

### Put it back in the musician's hands

**Keep playing through a routing problem.** The musician can cut a cable or invoke Panic even when the musical path is busy. Patchbay reports what is connected. The surface owns the gesture and the lights. No text prompt is needed to continue.

| What the player chose | What the surface conveys |
|---|---|
| Close a loop | Connected, with the [one-tick delay](GRAPH.md#feedback-you-can-see) visible |
| Open the loop by changing its input | The automatic delay indication disappears. An explicit Return keeps its delay. |
| Invoke [Panic](docs/adr/0002-stop-at-handoff.md#panic-stays-engaged-until-resume) | Musical output stays suspended. Keep the wiring visible and editable until the player explicitly chooses Resume. |
| Move from Glass to a configured but unplugged synth | Glass is disconnected. The [pending pad pulses](../patchbay/SCOPE.md#move-to-an-unplugged-synth) until that synth returns or the player disconnects it. |
| Try an edit that genuinely fails | Show the actual wiring. A brief flash on the affected pad is an idea to test. |

[GridPico's APC renderer](https://github.com/NevynIt/gridpico/blob/2fa07061ca184bee3b4c56f3320a6d7efc78adb0/frontends/apc/apc_physical.c#L37-L53) pulses a pending route and distinguishes active, available and unavailable cells. [After a toggle](https://github.com/NevynIt/gridpico/blob/2fa07061ca184bee3b4c56f3320a6d7efc78adb0/frontends/apc/apc_physical.c#L577-L599) it refreshes the actual state. Try a distinct failure indication on the surface. Keep a pending connection distinguishable from a failed attempt.

GridPico also has a [physical Panic gesture](https://github.com/NevynIt/gridpico/blob/2fa07061ca184bee3b4c56f3320a6d7efc78adb0/frontends/apc/apc_physical.c#L647-L652). Its [hardware notes](https://github.com/NevynIt/gridpico/blob/2fa07061ca184bee3b4c56f3320a6d7efc78adb0/docs/FINAL_PICO_MANUAL.md#L117-L125) distinguish accepting the command, sending messages and hearing silence. Check each outcome independently.

**A second gesture, on a performance surface.** Play a chord progression. Recover the last two bars using a P-85 command. On the APC performance page, hold a pad to hear those chords through a prepared arp route. Let go to return to the chords, or latch the arp and overdub a reply. Another player moves Colour. Keep their change throughout. The ordinary routing page always uses tap to toggle.

## One performance, three ways in

| What the player wants | What appears |
|---|---|
| **Play** a part | APC pads, a Circuit Tracks-inspired step view, the P-85 wrap and a small first bank of musical controls. The same part can have different physical layouts. |
| **Patch** a sound | A matrix of exposed sources and destinations. A surface can offer instrument selection and Learn alongside the matrix. An instrument with a hundred internal connections can still take one column. |
| **Build** an instrument | Open a group, change its wiring or assembly, and choose the ports, presets, controls and gestures a player gets. Save a new version while retaining its editable source. |

These are views of one running rig. A draft can diverge from it. Changing a live route must survive a trip through the editor, and a matrix edit must leave hidden wiring intact. The patchbay can present an advanced connection by its group's name. A blank cell must never conceal an active connection that would be destroyed by editing it.

### What the labs would protect

- **Sequencer.** Playback is a source, recording a sink and the live arp a processor. Monitoring uses a parallel connection. Route an older take through a filter into a new take. That take becomes available on a later pass. One engine keeps time throughout.
- **DSP.** Start with favourite controls. Eight is a bank size to try. For a six-operator FM sound, selecting an operator could put its ratio, envelope and depth under the same knobs. Direct CCs remain available across banks.
- **Surfaces.** Authors publish musical names, ranges, suggested bindings, banks and actions. Each surface chooses the physical presentation. A custom interface can coexist with these controls.
- **Patchbay.** A matrix edit changes just the selected public connection. Use the browser to configure [composite ports](GRAPH.md#read-the-ports). Keep a prepared performance playable after the browser closes.

**Every matrix edit works like pulling or plugging a cable.** An audition can restore a connection when the player lets go. It never restores the history of notes on that connection. [Try pulling a cable while a chord rings](GRAPH.md#change-a-cable-while-a-chord-rings). A note can stay on. An explicit Panic action is separate.

### Build a multichannel instrument

**Agreed scope.** The simple hardware audio matrix has one channel per slot. The browser handles multichannel setup. The rig keeps playing when the browser disconnects.

**Browser rehearsal inspired by Cantabile.** Play one drum kit. Send the kick to the bass amp, the snare to a delay and the two room channels to the computer. Put the delay inside the group and keep its controls accessible.

```text
                  Studio Kit
Pads ── MIDI ──→  Kick            ──→ Bass amp
                  Snare → Delay   ──→ Monitor
                  Room L          ──→ USB 1
                  Room R          ──→ USB 2
```

| Try this in the browser | Cantabile reference |
|---|---|
| Open Studio Kit, change the snare delay, then collapse the group. The four named outputs and their cables stay put. | [Racks and configurable ports](https://www.cantabilesoftware.com/guides/racks) |
| Drag Room R to USB 4. Switch to a compact list, expand Studio Kit and see the same route. Change it back from the list. | [Routing diagrams](https://www.cantabilesoftware.com/guides/routingDiagrams) and [routes by object](https://www.cantabilesoftware.com/guides/portsAndRoutes) |
| Move the rig to a different interface. Reassign the named monitor and recording destinations once, leaving the kit intact. | [Hardware and instrument port mappings](https://www.cantabilesoftware.com/guides/configuringAudioPorts) |

Use the existing miniMIDI **group** for this experiment. Each visible audio cable still carries one mono channel. Cantabile has [automatic channel mappings](https://www.cantabilesoftware.com/guides/audioPortToPortMapping). miniMIDI keeps splits and unity-gain sums deliberate.

**Q42 · One kit, two slots.** In the browser, put Studio Kit’s Kick on slot 1 and Snare on slot 2. Leave Room L and Room R wired to USB. Close the browser. The player can now route Kick and Snare independently on the hardware while the same kit keeps playing. Each slot exposes one chosen output. Publishing another output creates no second instrument.

## Bring the workshop with the instrument

```text
Open START.HTM  →  connect  →  open a project from miniMIDI's SD
        ↓
Edit a draft  →  compile in the browser  →  add to the library
        ↓
Choose when to play it  →  disconnect  →  continue on the hardware
```

Jill wants the editor and compiler to travel with the firmware, with room on SD for the full tools, projects and assets. Try a small read-only start page that asks miniMIDI for the matching tools and project files. Leave the card under the instrument's control. Keep an offline copy of every required dependency. Test from a fresh browser with the network disconnected and no local server.

Use JavaScript to run the compiler in the browser. Try the existing WebAssembly assembler for patch code. A portable program can refer to native routines already available on the target. Have the device check the package and resources before adding it alongside other programs. [Jill confirmed that installing and choosing to play are separate operations](docs/adr/0004-install-before-activation.md). SD capacity, installed storage, active RAM and processing time each have their own limits.

| Evidence today | Still to prove |
|---|---|
| The [USB lab](../usb-descriptors/README.md#flash-and-play-offline) ships an offline page on a read-only drive. Its browser test used a serial bridge. | Test the real device chooser, loading the full toolset and editing the device's SD files. Test the intended computers and browsers. |
| [Studio](../dsp-vm/web/machine.js#L34-L54) accepts source and compiled packages. Its [engine loader](../dsp-vm/web/engine.js#L75-L86) currently fetches WebAssembly assets. | Package the compiler for an offline launch. Test the [installation design](../dsp-vm/docs/adr/0019-link-named-buffers-at-installation.md) with two programs and a failed third install. Check for audio interruption during storage writes. |
| The demo [requests quiet when the page closes](../usb-descriptors/demo/start.html#L389-L396), and [USB unmount also quiets the device](../usb-descriptors/firmware/device.cpp#L642-L653). | Start a local loop into an independently connected instrument. Close the page, then remove the computer while the rig remains powered. Keep the local loop playing. Observe any last messages the browser sends before it closes. Reconnect and verify the take, routing and controls. Test power-cycle recall separately. |
