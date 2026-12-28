# Four reusable file types

The hardware profile describes the physical device and connections. The configurator maintains it as a reusable reference. Multiple firmware profiles can target the same hardware.

A firmware profile describes the memory layout, available modules and operating configuration. Multiple performances can use one firmware profile.

A performance records the modules selected for the slots and their settings. The device can edit, save and recall it. Check its requirements against the target firmware so a different compatible firmware can run it. An exact firmware identity match alone should not be required.

A song records musical work created with a performance. Multiple songs can use the same performance. A song remembers the performance slot it was prepared for, such as slot 25. Replacing the performance stored in slot 25 changes what that reference resolves to. The song does not automatically copy or pin a revision. Keeping the library simple takes priority over reproducing every previous sound exactly.

A performance slot in storage is distinct from a module slot within a performance. Loading a song always leaves the active performance in place. If performance 28 is active and the song references slot 25, opening the song keeps 28 active. The reference is informational and never triggers automatic recall.

These are distinct purposes. Each performance still uses the [same format when exported](0005-performance-export.md).

Loading a performance never switches or installs firmware automatically. Compatibility is checked against the active firmware. The term “performance” is provisional pending a clearer user-facing name.
