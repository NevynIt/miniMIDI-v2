# How a pin assignment is checked

A board declares which pins you can reach and which of them already have jobs. In the board profile, use `wiring.pio` to name the buses that can use programmable I/O. For example, the Pico profile declares the following list.

```yaml
pio: [i2c, spi, sdio, i2s, tdm]
```

The checker first tries native hardware and the specific routes supplied by the profile. It also considers consecutive GPIO groups for each capability in the list. You can start on an odd pin. For example, GP3 and GP4 can carry SDA and SCL through PIO. They need no entry in the route table. A hole in the GPIO numbering breaks the group even if the two names appear next to one another in the profile.

| Bus | Signal order on ascending pins |
| --- | --- |
| I²C | SDA, SCL |
| SPI | SCK, MOSI, MISO, CS |
| SDIO | CLK, CMD, D0, D1, D2, D3 |
| I²S | BCLK, LRCLK, DIN |
| TDM | BCLK, FS together. Choose a separate DATA pin for a peer or a DIN, DOUT pair for a codec. |

These orders describe the default driver assumptions. A profile can still give an explicit route with a different layout. Suggestions use the same checks as a manual edit. Each suggestion fills missing assignments after approval and preserves wires already specified.

## Clock and data on miniMIDI v2

The prewired [Four-slot](../../../hardware/base/interface/base_gpio_map.csv), [Two-slot](../../../hardware/base-two-slot/interface/base_gpio_map.csv) and [Compact](../../../hardware/base-dual-face/interface/gpio_map.csv) Bases describe the following backplane in their wiring section.

```yaml
tdm: {bclk: GP20, fs: GP21, data: [GP24, GP25, GP26, GP27]}
```

One clock program serves participants on the same pair. A separate data program can use one of the shared MCU lanes. Codec receive and transmit signals use GP22 and GP23. The checker identifies clock and data groups separately in each resolved TDM route. It rejects a shared pin if its signal changes or its clock source differs. Firmware still has to allocate time slots and control which device drives a line at any instant. Pin feasibility alone cannot demonstrate correct timing, output gating or available PIO instruction space.

A backplane peripheral has a TDM peer port with signals `[bclk, fs, data]` and follows the Base clock. Use `clock: follower` on its connection. When the peer is a separate board, include its `peerPins` too. A GPIO terminal lists only `[data]` and uses a pin declared in `wiring.terminals`. Reserved terminal and data pins stay unavailable for unrelated routes.

## Saved stack and discovery

The optional design field `stack` stores the recipe that created the electrical graph. The graph remains the source of wiring checks after manual edits. Compact has two faces. The other Bases provide four discovery branches. Each array lists positions in order starting at the Base, including spacers.

```yaml
stack: {base: base, bays: [[processing, audio, ui], [spacer, led], [], []], sd: true}
```

[Discovery](../../../docs/product-guide/miniMIDI-v2.md) opens only one module at a time. With `wiring.oneSwitchAtATime: true`, devices behind distinct sibling switches on a branch can repeat their addresses. Those switches must still have distinct addresses, and two devices on the same active path still conflict. Other boards keep the conservative assumption that independent switches may be active together.
