# miniMIDI Configurator

[Hardware Designer implementation plan](PLAN.md) · [Decisions](docs/adr/)

## Try the Hardware Designer

Start with the board you have and describe the parts you want to connect. The designer lets you save unfinished work and check it before you assemble anything. All edits happen in your browser. The editor has no access to the board.

Open the [Hardware Designer](https://ai.dweomyr.it/minimidi/configurator/) in Labs. The [hosting notes](HOST.md) describe the authenticated route. For a local copy run this command from the repository root and open [the editor](http://127.0.0.1:8115/).

```sh
python3 -m http.server 8115 --bind 127.0.0.1 --directory configurator/web
```

1. Choose **Raspberry Pi Pico**, then **I²C OLED**. The display block shows the address it expects. The board and the display each have a profile in your library.
2. Select the display and open **Profile**. Change `fixed: 60` to `fixed: 61` to describe a different display. The diagram now shows 0x3d. This edits the shared profile for every instance of that display. It cannot change a physical address.
3. Switch to **Design** to see which parts this project uses. You can edit the same design in YAML or on the diagram. A syntax error leaves the last valid diagram visible. Use **Save raw YAML** to keep an unfinished text edit.
4. Choose **Save design** to take the wiring, used profiles, PCB data and diagram positions with you in one YAML file. In a new tab, choose **Open design** and select that file. **Save library ZIP** also preserves profiles that you have yet to use. If a local profile has a higher revision, review the warning before saving again.

The [YAML reference](web/model/README.md) describes the files. The [standard library](web/standard.zip) is an editable starting point. Portable designs can use up to 8 MiB. The [profile and ZIP limits](evidence/H03.md) still apply to library files.

## Start small or explore a stack

For a first design, open a Pico 2 with an OLED and a microSD reader. Choose [SPI](https://ai.dweomyr.it/minimidi/configurator/?example=pico) to use four pins for the card or [four-bit SDIO](https://ai.dweomyr.it/minimidi/configurator/?example=pico&card=sdio) to try a six-pin PIO layout. The display stays on GP6 and GP7. You can edit either example and save your own copy.

To understand a larger design, start with **Port diagram**. **Choose a board** lists the occupied positions. For example, 1A sits next to the Base in bay 1 and 1B sits above it. Projects with more than twelve buses open with the position list visible when they have a stack. Open **GPIO**, **Blocks** or **Handoff** from the navigation bar when you need the details.

### Trace a device through the switches

[Follow the Audio board in 2A](https://ai.dweomyr.it/minimidi/configurator/?example=stack&view=codec). The Base talks to its switch at 0x72. Channel 1 leads to the Audio board’s switch at 0x70. Its channel 0 reaches the codec at 0x18 and the EEPROM at 0x50. Devices on another branch can have the same address, so the switch channels are part of the route.

In **Wiring**, search for `2A 0x18` and choose **Trace**. Choose the codec from **All participants** to see only its route, including both switches. **Back to Wiring** opens the same bus for editing.

### See the four processors on Compute

[Open Compute](https://ai.dweomyr.it/minimidi/configurator/?example=compute). The Base discovers one board. Inside it, four RP2350A processors share the same four TDM data lines and clock pair. U1 also starts the other three processors. Choose **Wires & pins**, select **U4**, then select its heading to inspect all 30 GPIOs. **All four** shows the shared wiring for that board.

The [Compute A0 design](../hardware/compute/README.md) is a proposal. These connections describe the planned wiring. The firmware planner still needs to assign the time slots.

## Plan USB ports

[Try the Processing selector](https://ai.dweomyr.it/minimidi/configurator/?example=stack&view=usb). Choose **High** under **Preview JP2**. The Host socket now reaches the native controller through both switches. J1 stays visible with its data path disconnected. Choose **Low** to restore both paths. **Saved setting** is the separate choice that the firmware planner receives. Use **USB ports** in the port diagram to open this view in any supported project.

[Try a Pico 2 with two USB ports](https://ai.dweomyr.it/minimidi/configurator/?example=usb). Under **Added USB ports**, change the Host pair or its connector. Assign both roles to the native controller to see why the design needs another path. The [USB guide](web/model/usb.md) explains the hardware model and the [Firmware Designer requirements](web/model/usb.md#requirements-for-firmware-designer).

## Follow a signal

[Open the two-stack example](https://ai.dweomyr.it/minimidi/configurator/?example=stack). The Base has a local microSD reader. Processing adds a second reader on another processor. Although both chips use GP16 through GP19, they can talk to their own cards independently.

- Choose **Overview** to see what the paths carry. **Wires & pins** shows the two ends of each signal. **Both SDs** isolates the readers. The names above the blocks tell you which processor owns each set of pins.
- Choose **Trace GP20** to follow one bit clock to Processing and the Audio codec. A dot marks a junction. Crossing lines alone do not connect. Select a participant and use **Show in Wiring** to inspect the assignment.
- Choose **Follow codec** to see the same chip on its audio and control paths. In **I²C paths**, channel 1 on the Base switch leads to the Audio board. Channel 0 on its switch leads to the codec at 0x18.
- **All connections** keeps the wires that cross a group boundary visible. Folded boards list their devices. Select a shared trace to see its participants or **Expand all** to inspect the individual parts. **Signals** simplifies the drawing by leaving the branches behind the root switch to **I²C paths**.
- **Stack headers** pairs all 28 contacts at one board boundary, including supply, ground and unused contacts. Choose the next board to continue up a stack. **Local I/O** covers memory, USB and control. **GPIO traces** follows each processor pad to other contacts on its PCB.

Drag a heading to move a block or use the arrow keys while the heading has focus. Drag the background to pan. On a phone, choose **Full screen**, then **Fit all** or **Frame** on a selected signal. **Undo** reverses the last move in the current view. **Auto layout** resets that view. These controls affect the drawing only. Use **Wiring** or **Design YAML** to change the circuit.

Open **GPIO** to see the pin ledger. Select a processor and search for a pin, net, chip or pad. A pin marked **on board** already reaches a physical circuit. Check its net before trying to reuse it. **Shared** records multiple logical uses, such as a single clock serving several lanes. **NC** means the board data marks the contact as unconnected. **Unknown** flags missing evidence. The board inventory includes optional and unpopulated footprints.

## Assemble miniMIDI v2

In **Library**, open **Build a miniMIDI stack**. Try the two-stack example to see a Processing board under a UI board and an Audio board under an LED panel. Or choose a Base and add your boards one layer at a time, starting next to the Base. The Two-slot Base has two more bays underneath. A Spacer takes a position and changes the address of the next board. UI and LED finish a stack.

Expand **Review connections and limits** to check the plan. **Create wired design** builds the buses and locks the prewired signals. It asks before replacing an existing project. Expand a board in **Blocks** to edit its connections. Save the project as YAML to keep both the initial layout and your changes. **Recall design layout** copies the original positions back into the builder. Creating another design from them generates fresh wiring and discards manual changes if you approve the replacement.

Choose **Parts** next to a layer or open **Board internals**. Search Audio for `TLV320`, expand U1 and tap a net to see the other pads it reaches. The [inventory](evidence/H19.md) covers 12 board designs, including the candidate Compute layout. The [stack builder](evidence/H20.md) uses functional endpoints to represent boards. Fixed parts such as resistors belong to the board inventory.

## Check a programmable route

On a Pico, choose GP3 and GP4 for an OLED. The designer uses the board’s PIO capability to recognise the pair. With GP8 and GP9 it prefers native I²C. The [routing guide](web/model/pio.md) explains the signal order and how to define a programmable capability in a custom profile. Keep additional application metadata under `extensions` in the design or profile. Unknown routing rules still require support in the checker.

The miniMIDI Base provides the common TDM clock pair. In **Handoff**, compare the clock and data assignments across the participants. Firmware must still schedule the data lanes, assign time slots and check actual PIO resources. A clear design check does not verify power, clearance, drivers or timing.

## Explore the wiring on a phone

Tap any section heading to fold or reopen it. The top links reopen their destination. You can hide Wiring while editing a profile and return to the same expanded buses.

Expand **Reference designs**, choose a project and tap **Open reference**. Save any work you want to keep first. The library includes 24 profiles and ten editable projects.

- **Pico • Alternate I²C** starts on GP8 and GP9. In Wiring, choose an SDA and SCL pair and press **Apply pair**. Pico and Pico 2 each offer 42 native pairs per controller. Check the wiring for conflicts with the other components.
- **Pico • Twin displays** uses two displays with address 0x3C. Each has its own switch branch. Move them onto the same branch to see the address conflict. The design assumes only one branch is active at a time.
- **Pico 2 • Four-bit microSD** shows the six signals for a four-bit SD connection using PIO. Compare it with the SPI card in **Four-slot Base • Audio and UI**. Follow the codec’s I²C control and TDM audio connections separately.
- Try the two-slot and Compact Base variants to compare connector positions. **Four-slot Base • Discovery and MCU lanes** shows how the Base identifies boards and supplies the shared clock and data lines. See [coverage and board sources](evidence/H14.md) for what each profile models.

Tap a block to see its name and profile revision in the bar above the diagram. **Editor** takes you to the YAML and **Block** takes you back. Check the heading before editing. **Design YAML** changes this project. **Profile YAML** changes every instance that uses that profile, including both displays in the twin display example.

## Try a wiring conflict

Download the [display and card design](web/examples/conflict.yaml) and choose **Open design**. The display and card reader both use GP6. Under **Wiring**, open the cards bus and the reader. Unlock CS, the signal that selects the card, and choose **Find suggestions**. Decline the move to GP5 and check that GP6 remains assigned. Accept the move to see the corrected wiring and YAML. You can save either version.

## Reuse a wired group

Open the [nested panel design](web/model/panel.yaml). Expand the Panel block to see its parts. In **Groups**, export the Panel and import it into another project. Only the exposed bus is available outside the collapsed group. A second display at the same address still conflicts with the hidden display.

Open **Checklist** to filter wires by component, signal or colour. A checkmark records a wire you fitted. A lock keeps suggestions from moving it. The original project remembers both. A new copy retains the colours and locks and starts with its wires pending. The **Handoff** view lists the wiring, reservations and choices left for firmware design. Physical verification requires a separate test.

## From parts to music

This milestone covers the first step of the planned workflow.

1. Describe the boards, devices and connections, including fixed wiring. Ask for suggestions where the wiring is open. Save a reusable hardware design even without the device.
2. Choose a firmware profile for that hardware. Decide how processors, shared buffers, arithmetic, clocks and communication links will work. The engine advances time for the tracks together. Musical position is a separate concern.
3. Choose the installed module catalogue. Installing a module makes it available. A rack determines which instances run.
4. Compare the design with the connected device. Explain what was detected, tested or left for the user to confirm. Prepare compatible packages and install what is needed.
5. Select a rack or another saved setup. Preserve the user's designs and musical data when changing setups.

## Scope and verification

The [decision records](docs/adr/) cover the larger workflow, including firmware, racks and songs. This application currently covers offline hardware design. Keep physical diagnostics, installation and live device control separate. The [rounds](rounds.json) follow the [primary ledger](../labs/orchestration/rounds/PLAN.md). See the [diagram and firmware handoff checks](evidence/H22.md), [USB routing checks](evidence/H23.md) and [Compute and bus checks](evidence/H24.md) for reproduction steps and limits.

## Starting evidence

- [One miniMIDI experience](../docs/one-minimidi.md)
- [Firmware architecture](../firmware/architecture/README.md), especially storage, bootstrapping and deployment
- [Existing capabilities and experiments](../firmware/inventory/README.md)
- [Original hardware inventory](../hardware/inventory.md)
