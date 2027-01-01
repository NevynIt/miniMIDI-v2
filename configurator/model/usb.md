# USB hardware and firmware planning

A USB connector has a location on a particular board. Its wiring determines which controller can reach it. Firmware chooses the services on that controller. You can try different jumper positions in the drawing without changing the saved design or touching a board.

[Open the Processing example](https://ai.dweomyr.it/minimidi/configurator/?example=stack&view=usb) · [Open the Pico 2 example](https://ai.dweomyr.it/minimidi/configurator/?example=usb)

## Follow the Processing selector

In **USB routes**, select **1A · Processing**. Start in **Overview** and choose **Low**, then **High**. Follow the blue line from the processor to the Host port. It changes from a pair of programmable I/O pins to the native USB controller. Choose **Wires & pins** to follow D+ and D− separately. Select either line to highlight every switch it crosses. The brown line shows the selection signal.

Both switches read the same physical jumper. GP22 reads that signal at startup. GP25 senses VBUS on J1 and cannot tell the firmware which data path is active.

| Processing A3 | J1 · Device | J2 · Host |
| --- | --- | --- |
| JP2 low | Native USB through U7 | PIO USB on GP4 and GP5 through U10 |
| JP2 high | Data disconnected | Native USB through U7 and U10 |

A disconnected data pair says nothing about whether the socket carries power. JP1 selects the board supply separately. U6 controls the Host supply. The PCB check follows the data nets through the series resistors and the two switch contacts. It checks the selector, the enable pins and the declared VBUS connections against the embedded board data. It cannot measure power, verify a fitted jumper, prove signal integrity or qualify a USB driver.

**Saved setting** controls what the firmware must support. Choose **Detect at boot** for a build that handles both positions. Choose **Expect JP2 low** or **Expect JP2 high** to plan a specific installation. Previewing a different position leaves that choice intact. Each Processing board has its own setting.

On the Two-slot and Four-slot Bases, J1 uses the native Device controller and J2 uses PIO Host on GP4 and GP5. The Compact Base has J1 only. Wireless Processing uses its own native USB pins. TRS MIDI and CV have a service header at J7. These paths are fixed.

## Add a connector

Choose a Pico or Pico 2 and add **USB Device** or **USB Host** from the library. Under **Added USB ports**, choose the processor and controller. Native USB uses the existing socket. For PIO, choose the D+ and D− pins in that order. The list shows consecutive exposed pairs and marks pins already in use. The checker reports conflicts without moving any wire. Two ports cannot use the same native controller at once.

For an external connector, describe its physical type and the VBUS arrangement. A Device expects an input and a Host needs a source. The VBUS note records how the circuit supplies or senses power. It does not enable a supply. A native Host assignment on a Pico still needs a suitable interface and a verified power arrangement. The examples describe wiring candidates.

## Read the YAML

The editable design records the processor by its component instance ID. For example, these entries describe the attached ports on a Pico 2.

```yaml
components:
  - {id: main, profile: pico2, revision: 3}
  - id: computer
    profile: usbDevice
    revision: 1
    usb: {processor: main, controller: native}
  - id: keyboard
    profile: usbHost
    revision: 1
    usb:
      processor: main
      controller: pio
      pins: {dp: GP4, dm: GP5}
      connector: USB-A
      power: External supply
```

The board profile lists available additions under `usb.add`. An onboard circuit instead declares `usb.ports` and complete `usb.modes`. The [Processing profile](../catalogue/processing.yaml) shows how to describe a selector. A profile can describe one shared high/low selector per processor. Each position lists every port exactly once, including disconnected ports. A fixed circuit has a single mode called `fixed`. A path names the controller, GPIO pair where applicable and the ordered switch references in `via`. The single native interface is exclusive within a mode.

A switchable board instance uses `usbMode: detect`, `usbMode: low` or `usbMode: high`. Omitting the field on a switchable board means detection at boot. The selector's default supplies the initial drawing position. The preview itself is never a measured value.

**Save design** includes a portable snapshot with USB routing (v3, or v4 for designs with Compute). Open older downloads in the current editor, resolve any missing profiles and save again. The standalone reader checks the saved snapshot against the design, embedded profiles and PCB data. From the configurator directory run the following command.

```sh
node firmware-input.mjs design.yaml > hardware.json
```

Read `hardware.processors[].usb` for each processor. A null value means there is no declared USB plan. Use the processor ID and the port ID together, since several boards can each have a J1. The plan includes the following fields.

| Field | How to use it |
| --- | --- |
| `ports` | Physical connector, role, VBUS direction, power note, optional sense pin and component reference. |
| `policy`, `expected`, `requiredModes` | Fixed wiring, a declared jumper position or detection at boot. Validate every required position. |
| `selector`, `modes` | Read the selector pin and match one entire mode. Never combine one port from low with another from high. |
| `signals` | Physical reservations. GP4 and GP5 still reach the switches when JP2 is high. |
| `hardware.review` | Unresolved choices and disagreements. The reader returns exit code 2 for review and 1 for invalid or stale input. |

## Requirements for Firmware Designer

The following work belongs to the firmware planner and runtime. Hardware Designer does not install firmware.

1. **Check a complete mode at a time.** Associate each requested service with a processor, port and role. Mark it required or optional. For example, a required serial console on Processing J1 rules out JP2 high. Show the affected port, position and service. Offer a compatible setting or a separate verified control path. Do not silently move a service onto the Base.
2. **Plan the Device interfaces.** Preserve the serial control and recovery path (CDC). Configure MIDI ports going to the computer, coming from it or paired for both directions. Configure audio streams in each direction and specify channels, sample rate and sample format per stream. Offer storage through USB Mass Storage Class (MSC) with an explicit media ownership and write policy. A read-only snapshot is a candidate when the device also uses the media. Treat optional HID controls as a separate service.
3. **Choose Host drivers.** Let the user include audio interfaces, MIDI devices, HID keyboards, mice, touchpads, mass storage and hubs independently where supported. Tell the user which driver, format or device family is unavailable. A connector alone cannot guarantee support.
4. **Budget each operating state.** Check actual native or PIO driver capabilities, endpoint and transfer limits, USB bandwidth, CPU time, memory, PIO instructions and state machines, interrupts, DMA and available Host power. Account for other buses on that processor. Budget the flash needed by every included driver. Count mutually exclusive runtime allocations separately only when the implementation can release and reuse them.
5. **Keep the computer-facing identity predictable.** Preserve the assigned VID and board serial. Derive a repeatable PID within the assigned range for the exposed USB composition. Check for collisions. Test MIDI counts, audio channels and composite layouts independently on Windows, including a return to the original profile.
6. **Resolve wiring before enumeration.** At startup read only the declared selector as an input. Check it against the supported modes before enabling the affected controllers. Report a mismatch, leave the affected functions inactive and keep a verified recovery route available. Enumerate peripherals afterwards. Keep channel assignments stable until the next boot or explicit rescan.

Replay the same portable file with two independently configured Processing boards. Confirm that requiring J1 in high mode fails, a compatible Host-only request passes the topology check and an ordinary Base still offers both data paths. Repeat with J1 optional and with deliberately inadequate driver and resource budgets. Live USB enumeration, recovery, power and timing require separate evidence.

## Design sources

- The checked-in miniMIDI Processing A3 schematic, `hardware/processing/02_USB_and_local_power.kicad_sch`, and the corresponding PCB inventory. The Base maps, other board sources and physical part references travel in the portable file.
- [Texas Instruments TS3USB30E data sheet](https://www.ti.com/lit/ds/symlink/ts3usb30e.pdf), DGS pin table 4-1 and switch truth table 7-1.
- The miniMIDI USB descriptor and Object Store labs, and the commissioning, discovery and resource allocation decisions in `configurator/docs/adr`.
