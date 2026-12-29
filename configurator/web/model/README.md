# Hardware YAML v1

From an ES module in web/ on a static server, load the [example files](../examples/) locally.

```js
import {example} from './examples/index.mjs'
import {read, write, inspect} from './model/index.mjs'

const {design, profiles} = await example()
const draft = read(write(design), 'hardware-design')
const {resolved, issues, warnings} = inspect(draft, profiles)
console.log(resolved.get('screen')?.ports[0].address.fixed) // 60
```

Node can pass `url => readFile(url, 'utf8')` from node:fs/promises to example.
No build step. The bundled [js-yaml 4.1.1](../vendor/js-yaml.mjs) and [MIT license](../vendor/LICENSE) come from the npm package's dist/js-yaml.mjs and LICENSE.

- read(text, optionalKind) accepts one YAML core document. validate(object, optionalKind) returns the same object. write(object) validates before emitting YAML. All throw on malformed input. Keep raw editor text separately on failure and update preview only after successful validation. Formatting, comments and hexadecimal spelling can change.
- inspect(design, profiles) returns resolved (Map by component ID), warnings (saved and current revisions), issues and incomplete. Missing references and unfinished choices are saveable. No issues means only that these initial checks passed. Duplicate profile ID and revision pairs throw. Highest supplied revision wins. No fetching or mutation. On deliberate save record each resolved profile's current revision on the corresponding component in a copy. Preserve unresolved references.
- To edit a library entry replace that entry in profiles with read(text, 'hardware-profile') and inspect again. Changing a fixed address describes different hardware. It cannot change a fitted device.

## [Executable schemas](schema.mjs)

Use the optional top-level `extensions` mapping for additional metadata on designs or profiles. Its contents survive a round trip and cannot grant routing capabilities. Use plain YAML data without aliases and finite numbers. Unknown fields elsewhere still report possible spelling errors. IDs start with an ASCII letter followed by letters, digits, underscores or hyphens. Each list has unique IDs. Positive integer revision tracks catalogue edits independently of each kind's version.

[Profile](../examples/pico.yaml) types are board, peripheral and platform. Source is a nonempty citation. Ports can be empty. An i2c controller port lists candidate native SDA and SCL pins on one controller. The example is a narrow subset with no wiring assignment. An [addressed device](../examples/oled.yaml) declares fixed or alternatively `address: {choices: [60, 61], method: Solder bridge}` using integers 8 through 119. Minimal spi device and i2s sink ports use id, bus, role and signals (a nonempty list of signal IDs). These describe requirements only.

[Design](../examples/design.yaml) primary references a component ID or is null for a blank draft. Components reference catalogue IDs and saved revisions. See [wiring](wiring.md) for buses, connections, board constraints and locks. See [assembly](assembly.md) for reusable groups and wire progress.

See [expanded routing](expansion.md) for native pairs, SDIO, codecs and I²C branches.

See [programmable routes and shared TDM](pio.md) for capability rules, Base reservations and stack metadata.

See [USB ports and firmware planning](usb.md) for controller choices, joint switch positions, the difference between previews and saved settings, and the data the firmware planner receives.

## Portable hardware designs

**Save design** writes a hardware-design v1 document. Its top-level components, connections, buses, locks, assembly evidence and groups carry the editable project. The optional stack recipe records how a project began. Rebuilding it would lose later edits. **Save raw YAML** preserves only the current editor text, including an incomplete draft.

These extensions travel with the project. Each has its own version.

| Field | What the next tool can use |
| --- | --- |
| `extensions.portable.profiles` | Each resolved profile and revision once. Missing profiles remain visible in the review list. |
| `positions`, `bindings`, `boards` inside the portable snapshot | Each board placement, its component references, source paths, tables and a single parts list for each PCB type. Combine placement and reference to distinguish two copies of U1. |
| `processors` | Per-processor pins, package pads, PCB nets, ownership, users, memory devices, USB connectors and nominal resources. The PCB tables record candidate and optional parts too. |
| `processors[].usb` | Resolved physical ports, selector, simultaneous routes, required operating modes and GPIO reservations. |
| `headers` | Each pair of mating connectors and the two local net names at every numbered contact. The two sides can have different names. |
| `paths`, `clocks`, `services` | Resolved bus owner, address, switch chain, possible route, shared clocks, card sockets, gates and other fixed services. Follow the design's bus and connection IDs to recover each switch selection programmatically. |
| `reservations`, `review`, `deferred`, `evidence` | Fixed uses, differences from the stack recipe, incomplete choices and questions for the firmware designer. |
| `extensions.verification.records` | Optional version 1 observations with component, test, source, UTC timestamp, route, outcome and detail. A failed manual check can flag the component as disabled for firmware planning. |
| `extensions.portLayout.maps` | Optional drawing coordinates for each mode, layer, filter and set of folded groups. Firmware can ignore this entire version 1 extension. |

A board's parts map uses the reference as the key. Each value contains the component value, footprint, do-not-populate flag and pad/net pairs in the order given by `partColumns`. Blank pad numbers occur on mechanical features. Board-local nets stay separate until a recorded connection joins them. For a custom board without a PCB inventory, the pin list comes from its profile and the assignments in the design. List all exposed and reserved pins in the profile to review the whole board.

The editor loads the saved PCB data and imports missing profile revisions. A newer local revision becomes active with a warning. A different local copy at the same revision requires confirmation before replacement. Saving regenerates the derived tables from the current graph. A download can contain an unfinished design. Inspect the review list before allocating resources.

### Compute connections

For each Compute position, find the entry with `kind: compute` in `services`. The board ID identifies the physical position. The same signal names on two Compute boards describe separate local circuits.

- `debug` contains three paths per target. Each path names the source GPIO, both package pads, the intervening part and both net names. Only SWDIO is bidirectional. RUN reaches the target through a transistor. SWCLK branches from one output on U1.
- `tdm` traces each processor's six signals to J100. The `connections` array refers back to the editable lane links. A clock path can serve all four links at once.
- A GPIO user points either to an editable `connection` or to a fixed `service` path. Follow `via` in the board's parts map to inspect intermediate contacts. The processor's dedicated debug pads are separate from its GPIO list.

Opening an older Compute project preserves its saved components, connector assignments and package pads. The editor adds missing interconnects from the Compute wiring table. Save the result to regenerate the paths. The reader checks those paths against the saved pin data.

### Read a download outside the editor

From the configurator directory run the following command with Node.

```sh
node firmware-input.mjs design.yaml > hardware.json
```

The reader accepts portable v4 for designs with Compute boards and v3 for other designs. Open an earlier download in Hardware Designer and save it again to include the current wiring. The editable design remains version 1. The reader loads the embedded profiles and PCB data without fetching a catalogue. It validates the graph and compares the derived snapshot with the editable wiring. It drops the drawing positions from the output. Exit code 0 means the model reported no outstanding differences. Code 2 returns usable JSON with issues to review. Code 1 reports malformed, unsupported or stale input. Reopen an edited project in Hardware Designer and use **Save design** to refresh the snapshot.

When the file contains current observations the reader exposes them as `verification`. A failed observation sets `requiresReview` and returns exit code 2. Read `disabled` as a request to omit that component from planning. The original component, its wiring and the failed result remain available for review. The PCB tables still describe the design. Stored checks describe a particular assembly at a particular time. Recheck the device before relying on an old report.

The check establishes internal consistency. Confirm fitted components, power and usable memory on the device before relying on them. The firmware designer must still choose task placement, drivers, memory budgets, PIO resources, DMA and TDM transmit schedules.
