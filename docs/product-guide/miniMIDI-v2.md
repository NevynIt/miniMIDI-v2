# miniMIDI v2

A visual guide to the modular MIDI and audio hardware.

![Exploded two-slot build with Processing and UI on the left, and Audio and RGB on the right](assets/two-slot-exploded.png)

Start with the two-slot Base A1. Add processing and audio below the controls and RGB panel. The same module interface works across the wider four-slot base and the Compact Base A0.

Engineering prototype · Nine active board revisions · KiCad 10.0.8

## What goes where

miniMIDI v2 is a modular platform for building and testing MIDI-controlled instruments and audio processors. The base connects the modules, distributes power and gives firmware a way to find and configure each board.

![System map of the two-slot build, showing the USB, control, audio and pixel paths](assets/system-map.svg)

### Play and control

A computer can connect to the flat base's USB device port, and a compatible USB peripheral can connect to its host port. The UI module adds twelve buttons and an OLED interface. USB and control behavior depend on firmware.

### Process and connect audio

Processing A3 adds an RP2350A with local USB and storage. Processing ESP32 A1 adds Wi-Fi and Bluetooth LE and can run standalone on USB-C power. Audio connects stereo analog I/O to the digital audio bus.

### Show feedback

The LED module adds an 8 × 8 RGB panel. The illustrated build places it at the top of the right-hand stack, leaving both its pixels and the left-hand controls accessible.

## Choose a base

All three bases use the same A/B module interface. Choose the footprint and the way you want the modules to face before choosing the stack order.

![The three base boards shown to a common scale with their connector positions identified](assets/base-comparison.png)

### Two-slot Base A1 · 140 × 50 mm

Two side-by-side stacks with the same controller, USB device/host, dedicated 5 V inlet and microSD as the wide A1. The finished 140 mm edge makes this a purpose-built short board. Discovery uses mux channels 0 and 1.

### Four-slot Base A1 · 280 × 50 mm

Four side-by-side stacks at 70 mm pitch. Controller circuitry occupies the first two bays. Bays 3 and 4 carry the backplane onward. The 140 and 210 mm markings are user-cut references on an intact fabrication outline.

### Compact Base A0 · 69.8 × 50 mm

One upward stack and one downward stack, with up to four logical positions per face. A single USB-C device port also supplies power. Independent discovery buses identify the faces, which share the audio bus and power budget.

## Stack a module

Think of a **bay** as a physical connector pair on the base, and a **height** as a board's position above or below that pair. The two A/B rows each have 14 contacts on a 2.54 mm pitch.

![Connector mating diagram showing base sockets, module pins and the alternating 180-degree rotation](assets/stack-mechanics.svg)

### Align A to A and B to B

Match the pin-1 marks on both rows. Across the two-slot base, bay 1 is at 0° and bay 2 at 180°. Across four bays the pattern is 0° / 180° / 0° / 180°. The asymmetric row locations provide an orientation cue.

### Rotate at each pass-through

Both Processing boards, Audio and Spacer have underside male pins and topside female sockets. The socket pair is laid out for the next board to rotate 180° in its plane. Both boards still face outward in the same direction.

### End with the controls or LEDs

UI and LED have lower headers only. Put either at the outward end of a stack. Use the mounting holes and hardware supports to carry load, and check USB plugs, jack tails, and switch and OLED clearance.

## Build on both faces

Compact Base A0 puts a standard module on each side of the base. The first lower module flips left-to-right so its component face points down and its underside pins enter the lower sockets.

![Compact base side view and top-view socket stagger with separate discovery buses](assets/dual-face.svg)

### Check the first connector pair

Viewed through the base from the top, lower A is at x = 65 mm and lower B at x = 8 mm. Both faces keep their pin-1 y coordinate at 8.49 mm. Opposing socket rows are staggered by about 3 mm to separate the bodies and tails.

### Count height on each face

Top starts on I²C0 at height 000. Bottom starts on I²C1 at height 000. The same module addresses recur independently. Layer each stack outwards with the same alternating rotation and terminal-board rules.

### Qualify the entire load

The four positions per face describe the connector and discovery capacity. The two stacks draw from one 5 V source. Check support, clearance, source current, inrush and audio timing with the intended combination.

## What the base manages

The base RP2350A handles the system-facing ports and coordinates the modules. The backplane carries several kinds of signals at once, with different rules for sharing.

![Signal lanes for shared 5 V, selected discovery, the audio bus and per-bay terminal data](assets/base-signals.svg)

### Power and startup

The flat bases use a dedicated 5 V inlet and distribute stack power. Compact uses its device receptacle and holds stack power off while firmware qualifies source current through the USB-C CC pins. Shared reset and IRQ signals support startup and module events.

### Audio clocks and time slots

The base supplies bit clock (BCLK) and frame sync (FS) for time-division multiplexed audio. The data lanes and codec paths are shared. Firmware must coordinate which intervals and lines each device uses, including codec output arming.

### Bay identity and terminal signals

Hardware slot-ID straps identify the bay on boards that read them. TERM0 and TERM1 are separate GPIO pairs for each bay or face. They support terminal-specific functions such as the LED panel's default data input on TERM0.

## Follow the I²C tree

The base first chooses a discovery branch. Each module with discovery hardware has its own addressed switch. Opening that switch's channel 0 exposes the module descriptor EEPROM.

![Two-slot I²C tree showing the root switch, both branches and the isolated module EEPROMs](assets/i2c-tree.svg)

### Select a branch

On two-slot A1, the RP2350A opens channel 0 or 1 on the root switch at `0x72`. Four-slot A1 uses channels 0–3. Software can scan one bay at a time, so separate bays can reuse the same module addresses.

### Read a descriptor

Probe a height address. If its module switch responds, select channel 0 and read the provisioned descriptor at `0x50`. Close the selected channel before moving on so devices with repeated addresses stay isolated.

### Select the face on Compact

Use I²C0 for the upper face or I²C1 for the lower face in place of root-switch selection. The address identifies position within that bus. The two faces retain a shared reset and audio backplane.

## Height becomes an address

Every bay starts at height bits **000**. A pass-through board or Spacer advances the position for the next board by shifting the two low bits up and letting the next board pull the new low bit high.

![Height ladder with 000, 001, 011 and 111 and a worked spacer example](assets/height-address.svg)

### Three coordinates serve different jobs

**Bay or face** identifies the discovery branch. **Height** selects a module switch at `0x70 OR height_bits`. **TDM slot** is an audio interval assigned in firmware. A physical module can use several audio intervals.

### A silent position still counts

In the illustrated left stack, inserting Spacer between Processing and UI changes the UI address from `0x71` to `0x73`. With no I²C device on the spacer, `0x71` is silent. Continue the scan through all four candidates.

### Fixed addresses can repeat

The EEPROM address `0x50` repeats behind each module switch. The UI also uses a local button expander at `0x20` and an OLED commonly at `0x3C`. Confirm the actual OLED address and pin order when fitting the display.

## Assemble and bring up

This two-slot example uses four functional modules. Start with a power-off fit check, then bring up one branch at a time before populating both stacks.

![Assembly sequence from bare base to lower modules to terminal boards and discovery check](assets/assembly.svg)

### 1 · Dry-fit the stack

Fit Processing in bay 1 and Audio in bay 2 using the pin-1 marks. Rotate UI and RGB to mate with the modules below. Check header engagement, support hardware, reach to ports and jumpers, and the OLED cable and switch travel.

### 2 · Prepare the supplies and modules

Use the flat base's dedicated regulated 5 V inlet. Confirm current headroom and the LED power and data selectors before applying power. If the LED rail uses an external supply, keep the common ground and select only the intended input. Provision the module descriptors as needed.

### 3 · Verify before adding load

At 100 kHz, expect `0x70` and `0x71` on each example branch. Read each `0x50` descriptor. Exercise controls, LEDs and audio in stages while checking rail droop, inrush and timing. Bring-up requires firmware and provisioned modules.

## Base A1 · Two-slot

The 140 mm flat base for the example build. Its RP2350A controls two bays while both stacks share audio clocks, data and the protected 5 V path.

![Front orthographic KiCad view of the two-slot base](assets/base-two-slot-front.png)

![Underside orthographic KiCad view of the two-slot base](assets/base-two-slot-bottom.png)

![Populated KiCad perspective of the two-slot base](assets/base-two-slot-perspective.png)

### Connect

J1 USB device · J2 USB host · J10 dedicated 5 V · J6 microSD. J100/J101 serve bay 1 and J102/J103 serve bay 2.

### Stack

Two A/B socket pairs at 70 mm pitch. Bay 1 faces 0° and bay 2 faces 180°. Start both stacks at height 000.

### Discover

Root switch `0x72` uses channel 0 for bay 1 and channel 1 for bay 2. The two branches share system power and TDM.

[Open schematic PDF](schematics/base-two-slot.pdf)

## Base A1 · Four-slot

The full-width A1 carries four physical module bays on one face, with active controller circuitry concentrated in the first two.

![Front orthographic KiCad view of the four-slot base](assets/base-front.png)

![Underside orthographic KiCad view of the four-slot base](assets/base-bottom.png)

![Populated KiCad perspective of the four-slot base](assets/base-perspective.png)

### Connect

J1 USB device · J2 USB host · J10 dedicated 5 V · J6 microSD. A/B sockets serve all four bays. Each bay also has a dedicated terminal GPIO pair.

### Stack

280 × 50 mm board, 70 mm bay pitch. Modules alternate 0° and 180° across the base. The 140 and 210 mm guides mark optional cuts requiring separate prototype validation.

### Discover

Root switch `0x72` uses channels 0–3 for bays 1–4. Slot-ID straps encode 00–11 on compatible modules.

[Open schematic PDF](schematics/base.pdf)

## Compact Base A0 · Dual-face

The compact RP2350A base puts one A/B socket pair on each face of a 69.8 × 50 mm board.

![Front orthographic KiCad view of the Compact Base A0](assets/base-dual-face-front.png)

![Underside orthographic KiCad view of the Compact Base A0](assets/base-dual-face-bottom.png)

![Populated top KiCad perspective of the Compact Base A0](assets/base-dual-face-perspective.png)

![Populated underside KiCad perspective showing the opposing sockets](assets/base-dual-face-underside-perspective.png)

### Connect

J1 USB-C device and 5 V inlet · J6 microSD. The base senses the source's advertised current and gates power to both faces.

### Stack

J100/J101 top · J102/J103 bottom. Turn the first lower module over left-to-right. Both faces share the 5 V budget and the TDM bus.

### Discover

I²C0 above, I²C1 below. Scan `0x70`, `0x71`, `0x73`, `0x77` independently on each face.

[Open schematic PDF](schematics/base-dual-face.pdf)

## Processing A3

A stackable RP2350A processing node with QSPI flash and PSRAM, local microSD and two USB-C data ports.

![Front orthographic KiCad view of Processing A3](assets/processing-front.png)

![Underside orthographic KiCad view of Processing A3](assets/processing-bottom.png)

![Populated KiCad perspective of Processing A3](assets/processing-perspective.png)

### Connect

J1 device and J2 host are the default USB roles. J6 is microSD. These are local ports on the processing node.

### Stack

Power and the shared digital audio/control signals enter at the lower A/B pair. The upper pair provides the rotated interface for the next module.

### Discover

The module switch and descriptor EEPROM expose the board to the base. Firmware configures the node's role on the TDM data lanes.

[Open schematic PDF](schematics/processing.pdf)

## Processing ESP32 A1

A stackable ESP32-S3 processing node with 2.4 GHz Wi-Fi and Bluetooth LE hardware for wireless MIDI.

![Front orthographic KiCad view of Processing ESP32 A1](assets/processing-esp32-front.png)

![Underside orthographic KiCad view of Processing ESP32 A1](assets/processing-esp32-bottom.png)

![Populated KiCad perspective of Processing ESP32 A1](assets/processing-esp32-perspective.png)

### Connect

J1 is the USB-C device and standalone power port. With power disconnected, set JP1 to USB for standalone use or STACK for stack power. J6 is the optional microSD socket. Route the external antenna lead clear of USB cables and metalwork.

### Stack

The board mates like Processing A3. The upper pair carries stack 5 V and shared signals to the next board after a 180° rotation. USB power serves this processor only.

### Discover

The height-addressed switch exposes the descriptor EEPROM at `0x50`. The base supplies the digital audio clock. Wireless MIDI operation depends on firmware.

[Open schematic PDF](schematics/processing-esp32.pdf)

## Audio

A TLV320AIC3101 codec converts between stereo analog signals and the digital audio backplane. Four through-hole PJ-3200 jacks connect the analog signals.

![Front orthographic KiCad view of Audio](assets/audio-front.png)

![Underside orthographic KiCad view of Audio](assets/audio-bottom.png)

![Populated KiCad perspective of Audio](assets/audio-perspective.png)

### Connect

J2 and J3 are stereo inputs. J4 and J5 are for line-level loads. Check tip/ring/sleeve continuity on the fitted jacks.

### Stack

The rotated upper sockets allow another module above the codec. The base supplies the TDM clock and frame sync. At 48 kHz, the design specifies 256 BCLK cycles per frame.

### Discover

The module switch exposes its descriptor and codec control bus. The base coordinates reset and arming for the codec's output onto the shared data path.

[Open schematic PDF](schematics/audio.pdf)

## UI

A terminal board for twelve momentary through-hole buttons and a separately mounted I²C OLED.

![Front orthographic KiCad view of UI](assets/ui-front.png)

![Underside orthographic KiCad view of UI](assets/ui-bottom.png)

![Populated KiCad perspective of UI](assets/ui-perspective.png)

### Connect

J1 OLED header order is GND, 3.3 V, SCL, SDA. Check the harness order at the display. Switches are nominally 6 × 6 × 5 mm.

### Stack

Lower A/B headers only. Fit at the outward end with the buttons and OLED accessible. Verify actuator travel and panel clearance.

### Discover

Module switch at the height address, EEPROM `0x50`, button expander `0x20` and typically OLED `0x3C`. The expander can signal through the module IRQ line.

[Open schematic PDF](schematics/ui.pdf)

## LED

An 8 × 8 matrix of WS2812C RGB pixels. The base can drive it through TERM0, and the expansion connectors also support chained pixel data.

![Front orthographic KiCad view of LED](assets/led-front.png)

![Underside orthographic KiCad view of LED](assets/led-bottom.png)

![Populated KiCad perspective of LED](assets/led-perspective.png)

### Connect

On J110/J111, pins 1–4 are EXT 5 V, GND, RGB IN and RGB OUT. Chain OUT to the downstream IN with a common return.

### Stack

Lower A/B headers only. JP110 selects stack or external LED power. JP111 selects TERM0 or RGB IN. Positions 1–2 are the default on both.

### Discover

The discovery circuit stays on stack 5 V in either LED power mode. The local switch exposes the module's `0x50` descriptor.

[Open schematic PDF](schematics/led.pdf)

## Spacer

A passive two-layer board that adds mechanical separation, rotates the next module and advances its logical height.

![Front orthographic KiCad view of Spacer](assets/spacer-front.png)

![Underside orthographic KiCad view of Spacer](assets/spacer-bottom.png)

![Populated KiCad perspective of Spacer](assets/spacer-perspective.png)

### Connect

Underside J100/J101 mate with the previous board. Topside J102/J103 present the rotated A/B pair. Power and the other backplane signals pass through.

### Stack

Lower B10 goes to upper B11, lower B11 to upper B12. Upper B10 is open for the next module's pull-up. Lower B12 ends here.

### Discover

The spacer consumes a logical position with no I²C device to acknowledge that height. Scan onward to reach any board beyond it.

[Open schematic PDF](schematics/spacer.pdf)

## Stack connector reference

Connector letters and pin numbers are logical across modules. Follow the actual pin-1 marks when a board is rotated or viewed from underneath.

![A/B connector map with the pins grouped by audio, discovery, power and slot control](assets/connector-map.svg)

### Reading the PCB views

Front and underside are straight-on KiCad renders viewed from the named face. The perspectives use the PCB's assigned models, including generic headers and component envelopes. Some optional connectors are modeled. The OLED mounts separately. Check clearances with the actual parts.

### Reading the schematic links

Each board page links to its own KiCad schematic PDF. Open the guide in a PDF reader that supports links to local files. Keep `schematics` next to the main PDF and `assets` next to the Markdown when moving the guide.

### Project status

The document describes the active engineering designs and the intended firmware behavior. The two-slot assembly, electrical loads and signal timing still require hardware validation.
