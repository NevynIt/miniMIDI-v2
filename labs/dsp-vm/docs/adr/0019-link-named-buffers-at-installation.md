# Link named buffers when installing a patch

A portable package carries its code, named buffer requirements and immutable assets. During installation from SD or USB, resolve names and placement requirements against the [device buffer map](0017-device-buffer-map.md) and store the program and its buffer plan in flash. Every installed patch occupies storage so selecting it later requires no linking, whether it runs from flash or RAM.

## Consequences

- A buffer name carries no physical address. Two packages declaring `shared B12` on one device refer to the same buffer even if their local operand numbers differ. The three scopes have distinct owners.

  | Example | Who sees the same cells |
  |---|---|
  | `private ring` (default scope) | One VM instance |
  | `instrument vibrato` | All parts and voices of one instrument |
  | `shared tremolo` | All patches using that shared name on this device |

- An incremental installation preserves existing links. Reject an incompatible addition and identify the conflicting requirement. Provide explicit controls over USB or serial to clear the installed library and reload from SD.
- A required placement must be satisfied for installation to succeed. A preference allows a compatible fallback with enough space. A delay that prefers PSRAM can use SRAM if it fits. A delay that requires PSRAM cannot.
- Keep exported packages self-contained. At installation, reuse one immutable table when its format and contents match. A matching name alone cannot establish that two tables are identical. Writable state stays subject to its declared sharing rules.
- Instructions use fixed local slot numbers. On activation, bind the required slots to available storage from the fixed pools. For example, two voices can both use local slot 0 for different private delay lines. Each slot already has a resolved purpose and needs only the base address, window size and access rights. This leaves instructions in flash unchanged.
- Installed patches occupy storage. Writable state belongs to the active instances. Release private storage when its VM leaves the active set and instrument storage when the instrument leaves. An idle voice still belongs to the instrument.
- Keep a shared buffer alive while any active reader or writer uses it. Initialise fresh writable persistent state to zero on first acquisition. Retain the contents across blocks and while adding or removing other users. Avoid clearing the same memory again on release.
- The [live fault policy](0013-live-fault-recovery.md) protects the engine. Unusual combinations, feedback and competing writers remain legitimate artistic choices. The host can flag them without blocking installation. Skip exhaustive checks of possible combinations. If the selected patches need more RAM than the pools have, fail that activation. The individual patches stay installed.

## Considered options

The [rack prototype](0014-global-buffer-numbers.md) wires packages by number. That makes a connection easy to inspect but forces authors to coordinate numbers and ties their choices to a device map. Resolving names at every activation would repeat work during a sound change.
