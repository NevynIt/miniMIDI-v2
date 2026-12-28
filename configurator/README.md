# miniMIDI Configurator

[Hardware Designer implementation plan](PLAN.md) · [Decisions](docs/adr/)

## Try the Hardware Designer

Start with the board you have and describe the parts you want to connect. The designer lets you save unfinished work and check it before you assemble anything. All edits happen in your browser. The editor has no access to the board.

The Labs route is `/minimidi/configurator/`. For a local copy run this command from the repository root and open [the editor](http://127.0.0.1:8115/).

```sh
python3 -m http.server 8115 --bind 127.0.0.1 --directory configurator/web
```

1. Choose **Raspberry Pi Pico**, then **I²C OLED**. The display block shows the address it expects. The board and the display each have a profile in your library.
2. Select the display and open **Profile**. Change `fixed: 60` to `fixed: 61` to describe a different display. The diagram now shows 0x3d. This edits the shared profile for every instance of that display. It cannot change a physical address.
3. Switch to **Design** to see which parts this project uses. You can edit the same design in YAML or on the diagram. A syntax error leaves the last valid diagram visible. Use **Save raw YAML** to keep an unfinished text edit.
4. Choose **Save design** for the project and **Save library ZIP** for your profiles. Keep both files together. In a fresh tab, import the ZIP and open the design. If a local profile revision has changed, review the warning before saving again.

The [YAML reference](web/model/README.md) describes the files. The [standard library](web/standard.zip) is an editable starting point. See [file limits and archive support](evidence/H03.md).

## From parts to music

1. Describe the boards, devices and connections, including fixed wiring. Ask for suggestions where the wiring is open. Save a reusable hardware design even without the device.
2. Choose a firmware profile for that hardware. Decide how processors, shared buffers, arithmetic, clocks and communication links will work. The engine advances time for the tracks together. Musical position is a separate concern.
3. Choose the installed module catalogue. Installing a module makes it available. A rack determines which instances run.
4. Compare the design with the connected device. Explain what was detected, tested or left for the user to confirm. Prepare compatible packages and install what is needed.
5. Select a rack or another saved setup. Preserve the user's designs and musical data when changing setups.

## Scope and verification

The [decision records](docs/adr/) cover the larger workflow, including firmware, racks and songs. This application currently covers offline hardware design. Keep physical diagnostics, installation and live device control separate. The [rounds](rounds.json) follow the [primary ledger](../labs/orchestration/rounds/PLAN.md). Use the [first integrated replay](evidence/H05.md) to check a local build.

## Starting evidence

- [One miniMIDI experience](../docs/one-minimidi.md)
- [Firmware architecture](../firmware/architecture/README.md), especially storage, bootstrapping and deployment
- [Existing capabilities and experiments](../firmware/inventory/README.md)
- [Original hardware inventory](../hardware/inventory.md)
