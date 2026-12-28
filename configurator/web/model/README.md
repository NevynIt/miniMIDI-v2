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
