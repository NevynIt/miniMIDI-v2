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
