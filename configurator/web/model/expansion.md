# R559 model contract

Existing read, write, inspect, options, edit and proposals in index.mjs remain the entry points. Keep v1 IDs and required fields. Catalogue owners declare both Pico controllers as separate ports with id i2c0 and i2c1, each native.sda and native.scl listing every supported alternative for that controller. Include the pins in wiring.pins. No implicit board lookup. Empty connections get existing group actions with complete tuples. Native routes in inspect(...).routes expose resource (controller port ID). Pass actions unchanged to edit.

Additional profile port examples

```yaml
- {id: card, bus: sdio, role: device, signals: [clk, cmd, d0, d1, d2, d3]}
- {id: control, bus: i2c, role: device, address: {fixed: 24}}
- {id: audio, bus: tdm, role: codec, signals: [bclk, fs, din, dout]}
- {id: switch, bus: i2c, role: device, address: {fixed: 112}, channels: 8}
```

Use separate SPI SD and SDIO profiles. Codec needs both control and audio connections. Declare exact controller wiring.routes tuples with the same signal keys for SDIO and codec, e.g. {id: audio, bus: tdm, mode: pio, resource: codecIO, pins: {bclk: B, fs: F, din: I, dout: O}}. Omit peerPins and clock on codec connections. Primary drives TDM clocks.

```yaml
buses:
  - {id: root, type: i2c, controller: main}
  - {id: branch, type: i2c, controller: main, via: {connection: muxLink, channel: 0}}
connections:
  - {id: muxLink, bus: root, component: mux, port: switch, pins: {sda: GP6, scl: GP7}}
  - {id: displayLink, bus: branch, component: display, port: screen, pins: {sda: GP6, scl: GP7}}
```

Channels start at zero. Repeat controller and physical pins through every level. inspect reports path errors as wiringIssues. Ancestors stay visible, different channels on one mux are isolated. Independent switches can be active together. Keep invalid references editable.

Each proposal includes resource when a route is resolved. Group actions fill only missing pins and leave existing assignments untouched. To request all pairs start with pins: {}. With one signal assigned use the remaining single-pin actions. A locked downstream wire also protects its upstream mux path. Use reconcile(previous,next) when changing a branch manually. A reusable group with a downstream bus needs to include the upstream switch.

Malformed signal declarations fail validation. Unresolved or cyclic paths stay saveable with mux-path, mux-cycle, mux-channel or mux-controller issues. A physical root has one shared set of signal pins and native resource claims. Distinct roots cannot reuse the same native controller on the same board. PIO placement and timing remain deferred.
