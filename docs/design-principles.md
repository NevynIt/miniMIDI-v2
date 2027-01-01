# miniMIDI design principles

**Start with a musical task someone can accomplish at home.** A player should be able to connect a keyboard to a USB synth, change how the keys behave in a browser, unplug the computer and keep playing. The smallest useful miniMIDI may be a firmware download for a standard development board.

Use this guide for product decisions across hardware, firmware, Studio, mobile apps and Labs. [One miniMIDI experience](one-minimidi.md) defines shared musical behaviour and release tests. The [build record](build-record.md) tracks delivered capabilities. These principles describe direction. A proposed profile, schematic comparison or simulator pass alone cannot establish hardware support.

## Choose the simplest useful instrument

1. **Start with USB MIDI.** Make computer-free routing a first-class use case. Prefer a USB device connection to a computer or mobile host and a native or PIO USB host for peripherals whenever the product needs both. A dedicated controller may need only device mode. DIN and TRS are optional adaptations.
2. **Reuse existing controllers.** Map an APC Key 25, Launchpad or existing piano before building another keybed or pad grid. Keep individual model profiles, controls, LED feedback and reconnection behaviour explicit. Build hardware where it changes the gesture, improves access or lowers the complete cost.
3. **Keep every product programmable.** Ship editable sources, a versioned target description, reproducible build instructions, example projects and an accessible recovery path. Let people change both the musical program and the application firmware.
4. **Give each piece a job of its own.** A controller can drive another vendor's synth. An instrument can recall a preset and make sound locally with its documented audio output. A bridge can route messages with no sound engine. A compact Base can coordinate a larger setup. None of these requires a Processing board as its central controller.
5. **Make the standalone path the default design test.** Store the active configuration locally. Explain exactly which peripherals and power sources are necessary to play. Avoid mandatory accounts, cloud services and permanently attached computers for performance.

## The first three builds to pursue

See the [board survey](board-survey.md) for priced alternatives, USB wiring constraints and comparison tests.

| Priority and use | Starting hardware | Musical demonstration |
|---|---|---|
| Minimum cost USB bridge | [Waveshare RP2350-USB-C 34641](https://docs.waveshare.com/RP2350-USB-C) and a suitable hub when needed | Save a split, transpose and route between two USB MIDI peripherals with the computer absent. |
| **Flagship home build** | [Waveshare RP2350-PiZero](https://www.waveshare.com/product/raspberry-pi/boards-kits/raspberry-pi-pico-13/rp2350-pizero.htm) plus [Waveshare 1.3-inch LCD HAT](https://www.waveshare.com/wiki/1.3inch_LCD_HAT), microSD and a controller | Choose a song with the joystick, play from an APC, change patterns, mute a track, save and recall. Add a supported audio output for local synthesis. |
| Higher capacity Linux build | [Raspberry Pi Zero 2 W with headers](https://www.raspberrypi.com/documentation/computers/zero.html), same HAT, microSD and USB audio | Recall the same set, compare larger sample libraries, more voices and effects, then measure startup time and audio deadlines. |

Aim for a shopping list, a downloadable image and plug-in assembly without a custom PCB or soldering on the two flagship paths. Specify a board with fitted headers or disclose the remaining assembly. Include the cost of the card, hub, power, cables and audio path. Always offer a useful first run with the fewest parts.

### Why the RP2350-PiZero is promising

The microcontroller board combines 520 KB SRAM, 16 MB flash, a TF/microSD slot, native USB and PIO USB. Leave optional PSRAM out of the baseline. The 240 × 240 HAT provides three buttons and a five-way joystick. Try navigation and selection on the joystick, with play/stop, page and back on the keys. Show song, tempo, selected instrument and activity locally. Keep editing available on a larger detachable display.

The following comparison uses physical header contacts from [the HAT map](../labs/probe-hub/r162/WIRING.md) and J5 on the [RP2350-PiZero schematic](https://files.waveshare.com/wiki/RP2350-PiZero/RP2350-PiZero.pdf). Numbers in the right column are RP GPIOs in the same order. Check the actual board revision before adopting a profile.

| Function | Physical contact or connector | RP2350-PiZero GPIO |
|---|---|---|
| LCD data, clock, select | 19, 23, 24 | 11, 10, 8 |
| LCD command, reset, backlight | 22, 13, 18 | 25, 27, 24 |
| Keys 1, 2, 3 | 40, 38, 36 | 21, 20, 16 |
| Joystick up, down, left, right, press | 31, 35, 29, 37, 33 | 6, 19, 15, 26, 13 |
| PIO USB D+, D− | J2 | 28, 29 |
| SD clock, command, D0–D3 | J1 | 30, 31, 40, 41, 42, 43 |

The LCD and switch pins are distinct from SD and PIO USB on this drawing. The [older RP2040-PiZero conflict](../labs/probe-hub/r162/WIRING.md) remains specific to that board. Keep separate firmware identities. Verify seating, clearance, HAT power, switch polarity, LCD refresh during SD reads, USB roles and simultaneous MIDI and audio traffic. Test every switch while streaming. Publish the exact cable and power arrangement and observed limits before describing a kit as plug-and-play.

### When to choose a Linux Zero

The original Raspberry Pi Zero is a single-core ARMv6 Linux computer. The Zero 2 W offers four Cortex-A53 cores at 1 GHz and 512 MB RAM. Prefer the latter for heavier workloads. Keep the original as a reuse target. Compare actual musical workloads, latency, boot, recovery and power before claiming a voice count. Start with the [existing Linux player and HAT setup](../labs/apc-emulator/r186/README.md).

The Zero family has one USB OTG data port. A hub expands host connections only. A second independent interface or bridge is needed for simultaneous wired USB device and host roles. A browser over the network is a useful additional display option. Track it separately from the wired display test.

## USB routing belongs in the core

| Profile | What to connect | Behaviour to prove |
|---|---|---|
| Standalone bridge | One host with an appropriate hub, controller and synth | Recall routing after power-up, handle clock, remapping, split, merge and feedback without a computer. |
| Computer and instruments | Device port to computer, host port to one or more instruments | Expose distinct MIDI ports and preserve local routes through computer attachment and removal. |
| Bridge Duo | Two independent USB device connections, one per computer | Forward chosen ports and channels in either direction. Restart either computer without resetting the other session. |
| Larger router | Additional independent device interfaces and optional host hubs | Identify each peer, prevent echoes, select one clock authority and measure loaded traffic. |

A virtual MIDI cable is a logical port within one session. Connecting two computers requires two device sessions. Keep MIDI performance, timing, panel feedback and maintenance distinguishable. Offer standard MIDI first and optional extensions for richer controls. Describe where audio goes separately.

Treat USB controller capability, connector role and power routing as three separate checks. The [34641 schematic](https://github.com/waveshareteam/RP2350-USB-C/blob/main/hardware/schematics/RP2350-USB-C.pdf) shares VSYS across connectors and the RP2350-PiZero drawing shares VBUS. Neither stock drawing establishes a safe dual-computer connection. For Duo verify independent VBUS detection and prevention of backfeed. For host mode verify CC configuration, power sourcing, hub behaviour and device enumeration. A documented adapter, jumper or cable arrangement is welcome when it actually provides the required behaviour. Include a connection diagram and forbidden combinations.

## Designer, Runtime and Display

**Designer runs in the browser.** Let the user choose a board, edit code or a graph, map ports, simulate controls and sound, inspect resource use, compile for the selected target and install directly over USB after initial loader provisioning. Require no local SDK for that workflow. Prefer local, offline-capable builds. Disclose remote compilation, inputs sent and permission requirements before transfer. Offer downloadable artifacts and source for reproducibility.

**Runtime owns the performance.** The instrument stores the applied routes, presets, clock selection and project. It owns active notes, scheduling, recording and audio. Keep control traffic bounded so a slow screen cannot stall playback. The simulator and hardware should consume the same project and action definitions. Compare the same input trace, including refusals and releases, across implementations.

**Display is detachable.** A computer browser, Android phone or tablet, iPhone or iPad should act as an optional view and controller via the instrument's USB device connection. A local LCD can coexist. Use a shared interface model with transport adapters. Evaluate [WebUSB](https://developer.mozilla.org/en-US/docs/Web/API/USB), Web MIDI or Web Serial in supported browsers, [Android MIDI](https://developer.android.com/ndk/guides/audio/midi) and [Core MIDI](https://developer.apple.com/documentation/coremidi) in companion apps. A working browser on one platform does not establish support on another. Publish tested OS, browser or app, cable, permissions and transport per function.

| Event | Required result |
|---|---|
| Attach or reopen a display | Read device identity, capabilities and a snapshot of applied state. Subscribe to changes. Keep playback, routes, focus and other views intact. |
| Edit from two surfaces | Show accepted values on both. Reject stale actions, resynchronise after gaps and avoid replaying edits on reconnect. Keep navigation local. |
| Unplug, lock or lose the app | Release notes, pedals and momentary gestures owned by the lost session. Keep unrelated notes, clock, recording, effects and routing running. |
| Lose an actual audio endpoint or clock source | Report the missing dependency and apply the declared fallback. Test this separately from losing a display. |
| Change a preset or program | Apply live where supported. Refuse an over-budget change without disturbing the current performance. |
| Replace application firmware | Enter maintenance explicitly. Identify target and revision, check image integrity, preserve compatible settings and recover after interrupted installation. A restart is acceptable here. |

For unplug continuity, keep power available independently of the display. On USB resets, restart only the affected session. A maintenance connection must never trigger automatic flashing. Document initial provisioning, protected loader entry and recovery separately for each MCU. Linux profiles need an equivalent image, update and rollback path.

## Hardware a hobbyist can reproduce

- Prefer existing boards and built-in bootloaders. For custom boards start with two layers, top-only SMD, 0805 or 1206 passives, visible leads and accessible connectors. Explain departures in terms of measured need and cost.
- Design for a low-cost **50 × 50 mm hot plate**. A long touch surface can have a compact assembly zone and passive copper elsewhere. Document the heating footprint, support, assembly order and hand-soldered parts. Demonstrate any multi-zone process before recommending it.
- Use readable schematics and silkscreen, orientation marks, pin labels, test points, service access and understandable jumpers. Publish editable CAD, BOM with alternatives, assembly instructions, firmware, recovery and a repeatable first test. Budget the whole working build including minimum orders and tools.
- Choose the simplest programmable controller that meets the musical task. For a ribbon or expressive keyboard compare suitable STM32 parts with touch sensing and USB against RP modules and dedicated sensors. Verify the exact package, boot path, sensing channels and concurrent timing. Preserve common actions and projects across MCU families.
- Explore Play as independent surfaces. Start with a ribbon, a small encoder panel or expressive keys. Add grids, lights or displays only when they earn their space. Test weak touches, chords and releases. Distinguish contact area from measured pressure. A self-contained synth, drum machine, sequencer or effects unit can reuse the same software.

## Review a new proposal

Record the answers in the project's brief and carry evidence into the build record.

1. What can someone play on the first day, with which parts, at what complete cost? What existing controller or board did we compare?
2. Which USB roles can run together? What happens with no computer, two computers, a busy hub, or one missing peripheral?
3. Can the owner edit, simulate, compile, install and recover the same project? Which steps need native software, a network or an initial programmer?
4. During a held chord with sustain, running sequence and recording, attach, edit, disconnect and reconnect the display. Log resets, missing events, stuck notes, audio gaps, timing and file continuity. Require no disruption attributable to the view.
5. Replay the [reference performance](one-minimidi.md#reference-performance). Name the affected targets, measured limits, unsupported features and next physical checks. Separate simulated results from observed hardware behaviour.
