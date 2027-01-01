# R553 interface · import from web/model/index.mjs

Use existing read, write and inspect(design, profiles). All arrays below are in the design. IDs are ordinary H01 identifiers. Example additions to the Pico display draft with an SD component named storage

```yaml
buses:
  - {id: displayBus, type: i2c, controller: main}
  - {id: cards, type: spi, controller: main}
connections:
  - {id: screenLink, bus: displayBus, component: screen, port: display, pins: {sda: GP6, scl: GP7}}
  - {id: reader, bus: cards, component: storage, port: card, pins: {sck: GP2, mosi: GP3, miso: GP4, cs: GP6}}
locks:
  - {connection: reader, signal: cs}
```

Bus type i2c, spi, i2s or tdm. Controller is a component ID and implicit participant. Each connection joins one endpoint to the bus. pins are controller-side signal to pin, possibly {}. Optional numeric connection.address for selectable I²C devices only. TDM adds peerPins and clock ('driver' or 'follower') on connection, signals bclk, fs, data. See web/examples/tdm.yaml and virtual.yaml. Assembly and groups remain separate arrays.

- options(design, profiles, connectionId) returns {signals, pins, addresses, method, locked}, all arrays of strings except addresses (numbers) and method (string). pins lists candidate controller pins including conflicting ones. Fixed address comes from profile port.address.fixed. Get port via inspect(...).resolved.get(component).ports.find(p => p.id === port).
- edit(design, action) returns validated copy. Actions {type:'pin', connection:'reader', signal:'cs', value:'GP5'}, {type:'lock', connection:'reader', signal:'cs', value:true}, {type:'address', connection:'screenLink', value:61}. Use false to unlock, null to clear pin/address. Locked edits throw. Add/remove buses and participants directly on a copy then validate. Manual conflicts are saveable.
- inspect adds wiringIssues (array of {code,message,...}), routes (array of {connection,mode} with native/pio/unsupported/incomplete), fixed and deferred (string arrays). issues includes wiringIssues and legacy codes. All issues have readable text via describe(issue).
- proposals(design, profiles) returns [{message, action}]. Apply only on confirmation via edit(design, action). Recompute after each change. No automatic rewiring.

## Constraints and replay

Load [conflict](../examples/conflict.yaml) with the standard library. Unlock reader.cs to offer GP5. [TDM](../examples/tdm.yaml) additionally needs [peer](../examples/peer.yaml). [Virtual](../examples/virtual.yaml) needs [host](../examples/host.yaml). Read each document separately. The virtual profile has no pin requirements.

An optional board wiring mapping contains pins (physical candidates), reserved (unavailable pins), and routes. Each route declares one exact signal group, mode and resource. See [Pico](../examples/pico.yaml). Native I²C also uses each controller port's own SDA and SCL lists together. Without wiring only those native pins are available. SPI CS is GPIO when omitted from a route. Signal keys should match port spelling. Pin IDs are case sensitive. Example synthetic I²C alternative for testing a declared implementation

```yaml
- {id: softBus, bus: i2c, mode: pio, resource: softwareI2C, pins: {sda: GP10, scl: GP7}}
```

A group action returned for an empty connection has shape `{type:'group', connection:'screenLink', value:{sda:'GP6', scl:'GP7'}}`. Pass the action unchanged to edit. It only fills open signals. Suggestions reduce current issues without adding new ones. They are local repairs, so no suggestion does not establish impossibility. Keep manual editing available. For TDM supply peerPins on creation. To change the peer or clock role update the connection on a copy and inspect again.

Mode describes the pin tuple only. Always read issues too. A native route can still conflict with another connection. Reserved pins and native resource bindings are fixed. PIO placement, DMA, IRQs and TDM slots remain firmware decisions. A route is a declared design assumption without driver or bench verification.
