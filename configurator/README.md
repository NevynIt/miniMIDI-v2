# miniMIDI Configurator

[Hardware Designer implementation plan](PLAN.md) · [Decisions](docs/adr/)

## Hardware Designer

[Open Hardware Designer in Labs](https://ai.dweomyr.it/minimidi/configurator/). A new workspace starts empty. Open a saved YAML file, choose a reference design or add a main board from **Component library**. The project stays in your browser. Download your changes before leaving the page.

Every section starts closed, including when you open a large design. Use the section headings or the links at the top to open the tools you need. **Design & components** shows the project name even when folded.

### Choose a reference design

Open **Reference designs** or use **Designs** in the navigation bar. Expand a board family and select a project. Each entry opens an editable hardware design. The editor asks before replacing your work.

- **Raspberry Pi Pico** includes a single OLED, two displays behind an I²C switch, SPI or four-bit SD storage, and a playback design with an I²S DAC.
- **Raspberry Pi Pico 2** includes display, storage and USB projects. The combined audio setup connects an OLED, an SDIO card reader, an I²S DAC and two USB ports.
- **miniMIDI** includes complete stacks with Audio, UI, Processing, LED or Compute boards. The dual Compute design has eight processors on two Compute boards in addition to the Base processor.
- **Wired R9** connects a WeAct RP2350B, an I²C display and a YD-RP2040. It covers the two boards and display used for the first physical checks.

### Check the assembled device

Open **Checklist** to see what you need to connect. On a standard miniMIDI stack, the PCB and stack connectors already carry the signals. Expand **Built-in paths** to follow a trace through its switches. Only added or changed wiring needs manual confirmation. A connected socket can still be empty.

Open **Verify** to record what works. Choose a component, describe what you observed and mark the check as passed or failed. You can leave a failed component out of firmware planning and continue editing. The design keeps its wiring and the failed result.

For the first automatic checks, [open Wired R9](https://ai.dweomyr.it/minimidi/configurator/?example=wired). The [bench guide](diagnostics/README.md) explains how to identify the two boards, check the OLED and test TDM in both directions. On a phone you can [open the recorded run](https://ai.dweomyr.it/minimidi/configurator/?example=wired&view=results) without a serial connection. Check the timestamps to see when each result was recorded.

**Save design** includes the results. Moving a tested wire or marking it disconnected retires the affected checks. An imported report cannot overwrite a more recent result. The separate display observation matters because an OLED can respond at its I²C address while its screen stays dark.

### Edit and save

Select a component in **Blocks** and open **YAML** to see its profile. **Selected instance** identifies the component. Editing a shared profile changes every component using that revision. Switch to **Design** to change the project instead. If the YAML contains a syntax error, the diagram keeps showing the last valid design.

**Save design** downloads the wiring, used profiles, board data and diagram positions in one YAML file. **Save raw YAML** preserves just the current editor text, including unfinished edits. **Save library ZIP** also preserves profiles you have yet to use. The [YAML reference](web/model/README.md) explains the portable format. Designs can use up to 8 MiB. The [profile and ZIP limits](evidence/H03.md) apply to the [standard library](web/standard.zip) and your own files.

### Navigate a stack

Open **Port diagram** and expand **Choose a board** to see the occupied positions. Position 1A sits next to the Base in bay 1 and 1B sits above it.

### Trace a device through the switches

[Follow the Audio board in 2A](https://ai.dweomyr.it/minimidi/configurator/?example=stack&view=codec). The Base talks to its switch at 0x72. Channel 1 leads to the Audio board’s switch at 0x70. Its channel 0 reaches the codec at 0x18 and the EEPROM at 0x50. Devices on another branch can have the same address, so the switch channels are part of the route.

In **Wiring**, search for `2A 0x18` and choose **Trace**. Choose the codec from **All participants** to see only its route, including both switches. **Back to Wiring** opens the same bus for editing.

### See the four processors on Compute

In **Port diagram**, select **Compute** and choose the board by position. The Base discovers one board per position. Each Compute contains four RP2350A processors.

- **Shared TDM** traces the four bidirectional lanes on GP2–GP5 and the clock pair on GP14 and GP15. All four processors share these signals. The firmware assigns time slots.
- **Debug & reset** shows how U1 starts the other processors. Select GP16 to trace the shared SWD clock. GP17, GP18 and GP19 carry data for U2, U3 and U4 respectively. GP20, GP21 and GP22 control the three reset transistors. On the receiving processors, SWCLK, SWDIO and RUN use dedicated package pads 24, 25 and 26.
- Select a processor heading to inspect all 30 GPIOs, or a wire to see its contacts and intermediate parts. The [Compute wiring table](../hardware/compute/candidate_pin_connections.csv) and [pin map](../hardware/compute/gpio_map.csv) supply these paths.

## Plan USB ports

[Try the Processing selector](https://ai.dweomyr.it/minimidi/configurator/?example=stack&view=usb). Choose **High** under **Preview JP2**. The Host socket now reaches the native controller through both switches. J1 stays visible with its data path disconnected. Choose **Low** to restore both paths. **Saved setting** is the separate choice that the firmware planner receives. Use **USB ports** in the port diagram to open this view in any supported project.

[Try a Pico 2 with two USB ports](https://ai.dweomyr.it/minimidi/configurator/?example=usb). Under **Added USB ports**, change the Host pair or its connector. Assign both roles to the native controller to see why the design needs another path. The [USB guide](web/model/usb.md) explains the hardware model and the [Firmware Designer requirements](web/model/usb.md#requirements-for-firmware-designer).

## Follow a signal

[Open the two-stack example](https://ai.dweomyr.it/minimidi/configurator/?example=stack). The Base has a local microSD reader. Processing adds a second reader on another processor. Although both chips use GP16 through GP19, they can talk to their own cards independently.

- Choose **Overview** to see what the paths carry. **Wires & pins** shows the two ends of each signal. **Both SDs** isolates the readers. The names above the blocks tell you which processor owns each set of pins.
- Choose **Audio clock** to follow one bit clock to Processing and the Audio codec. A dot marks a junction. Crossing lines alone do not connect. Select a participant and use **Show in Wiring** to inspect the assignment.
- Choose **Follow codec** to see the same chip on its audio and control paths. In **I²C paths**, channel 1 on the Base switch leads to the Audio board. Channel 0 on its switch leads to the codec at 0x18.
- **All connections** keeps the wires that cross a group boundary visible. Folded boards list their devices. Select a shared trace to see its participants or **Expand all** to inspect the individual parts. **Signals** simplifies the drawing by leaving the branches behind the root switch to **I²C paths**.
- **Stack headers** pairs all 28 contacts at one board boundary, including supply, ground and unused contacts. Choose the next board to continue up a stack. **Local I/O** covers memory, USB and control. **GPIO traces** follows each processor pad to other contacts on its PCB.

Drag a heading to move a block or use the arrow keys while the heading has focus. Drag the background to pan. On a phone, choose **Full screen**, then **Fit all** or **Frame** on a selected signal. **Undo** reverses the last move in the current view. **Auto layout** resets that view. These controls affect the drawing only. Use **Wiring** or **Design YAML** to change the circuit.

Open **GPIO** to see the pin ledger. Select a processor and search for a pin, net, chip or pad. A pin marked **on board** already reaches a physical circuit. Check its net before trying to reuse it. **Shared** records multiple logical uses, such as a single clock serving several lanes. **NC** means the board data marks the contact as unconnected. **Unknown** flags missing evidence. The board inventory includes optional and unpopulated footprints.

## Assemble miniMIDI v2

In **Library**, open **Build a miniMIDI stack**. Choose a Base and add your boards one layer at a time, starting next to the Base. The Two-slot Base has two more bays underneath. A Spacer takes a position and changes the address of the next board. UI and LED finish a stack.

Expand **Review connections and limits** to check the plan. **Create wired design** builds the buses and locks the prewired signals. It asks before replacing an existing project. Expand a board in **Blocks** to edit its connections. Save the project as YAML to keep both the initial layout and your changes. **Recall design layout** copies the original positions back into the builder. Creating another design from them generates fresh wiring and discards manual changes if you approve the replacement.

Choose **Parts** next to a layer or open **Board internals**. Search Audio for `TLV320`, expand U1 and tap a net to see the other pads it reaches. The [inventory](evidence/H19.md) covers 12 board designs. The [stack builder](evidence/H20.md) uses functional endpoints to represent boards. Fixed parts such as resistors belong to the board inventory.

## Check a programmable route

On a Pico, choose GP3 and GP4 for an OLED. The designer uses the board’s PIO capability to recognise the pair. With GP8 and GP9 it prefers native I²C. The [routing guide](web/model/pio.md) explains the signal order and how to define a programmable capability in a custom profile. Keep additional application metadata under `extensions` in the design or profile. Unknown routing rules still require support in the checker.

The miniMIDI Base provides the common TDM clock pair. In **Handoff**, compare the clock and data assignments across the participants. Firmware must still schedule the data lanes, assign time slots and check actual PIO resources. A clear design check does not verify power, clearance, drivers or timing.

## Inspect wiring on a phone

Tap any section heading to fold or reopen it. The top links reopen their destination. You can hide Wiring while editing a profile and return to the same expanded buses.

The library includes 26 profiles and 20 editable projects. The following projects exercise different wiring choices.

- **Pico • Alternate I²C** starts on GP8 and GP9. In Wiring, choose an SDA and SCL pair and press **Apply pair**. Pico and Pico 2 each offer 42 native pairs per controller. Check the wiring for conflicts with the other components.
- **Pico • Twin displays** uses two displays with address 0x3C. Each has its own switch branch. Move them onto the same branch to see the address conflict. The design assumes only one branch is active at a time.
- **Pico 2 • Four-bit microSD** shows the six signals for a four-bit SD connection using PIO. Compare it with the SPI card in **Four-slot Base • Audio and UI**. Follow the codec’s I²C control and TDM audio connections separately.
- Try the two-slot and Compact Base variants to compare connector positions. **Four-slot Base • Discovery and MCU lanes** shows how the Base identifies boards and supplies the shared clock and data lines. See [coverage and board sources](evidence/H14.md) for what each profile models.

## Resolve a wiring conflict

Download the [display and card design](web/examples/conflict.yaml) and choose **Open design**. The display and card reader both use GP6. Under **Wiring**, open the cards bus and the reader. Unlock CS, the signal that selects the card, and choose **Find suggestions**. Decline the move to GP5 and check that GP6 remains assigned. Accept the move to see the corrected wiring and YAML. You can save either version.

## Reuse a wired group

Open the [nested panel design](web/model/panel.yaml). Expand the Panel block to see its parts. In **Groups**, export the Panel and import it into another project. Only the exposed bus is available outside the collapsed group. A second display at the same address still conflicts with the hidden display.

Open **Checklist** to filter wires by component, signal or colour. A checkmark records a wire you fitted. A lock keeps suggestions from moving it. The original project remembers both. A new copy retains the colours, locks and factory paths. It needs fresh jumper confirmations and physical tests. The **Handoff** view lists the wiring, reservations and choices left for firmware design. Physical verification requires a separate test.

## From parts to music

The Hardware Designer covers the first step. The [Firmware Designer discussion brief](evidence/F06.md) collects the decisions, examples and open questions for the next step. See the [glossary](GLOSSARY.md) for the distinction between profiles, racks and songs.

1. Describe the boards, devices and connections, including fixed wiring. Ask for suggestions where the wiring is open. Save a reusable hardware design even without the device.
2. Choose a firmware profile for that hardware. Decide how processors, shared buffers, arithmetic, clocks and communication links will work. The engine advances time for the tracks together. Musical position is a separate concern.
3. Choose the installed module catalogue. Installing a module makes it available. A rack determines which instances run.
4. Compare the design with the connected device. Explain what was detected, tested or left for the user to confirm. Prepare compatible packages and install what is needed.
5. Select a rack or another saved setup. Preserve the user's designs and musical data when changing setups.

## Run locally

From the repository root run the following command and open [the local editor](http://127.0.0.1:8115/). The [hosting notes](HOST.md) describe the authenticated Labs route.

```sh
python3 -m http.server 8115 --bind 127.0.0.1 --directory configurator/web
```

## Scope and verification

The [decision records](docs/adr/) cover the larger workflow, including firmware, racks and songs. The editor works offline. The optional [diagnostics](evidence/H29.md) use the local USB serial ports of the Wired R9 pair. Automatic discovery on other assemblies and firmware installation remain separate work. The [rounds](rounds.json) follow the [primary ledger](../labs/orchestration/rounds/PLAN.md). See the [diagram and firmware handoff checks](evidence/H22.md), [USB routing checks](evidence/H23.md), [Compute and bus checks](evidence/H24.md) and [workspace and debug path checks](evidence/H25.md) for reproduction steps and limits.

## Starting evidence

- [One miniMIDI experience](../docs/one-minimidi.md)
- [Firmware architecture](../firmware/architecture/README.md), especially storage, bootstrapping and deployment
- [Existing capabilities and experiments](../firmware/inventory/README.md)
- [Original hardware inventory](../hardware/inventory.md)
