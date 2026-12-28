# Four reusable file types

The hardware profile describes the physical device and connections. The configurator maintains it as a reusable reference. Multiple firmware profiles can target the same hardware.

A firmware profile describes the memory layout, available modules and operating configuration. Multiple performances can use one firmware profile.

A performance records the modules selected for the slots and their settings. The device can edit, save and recall it. Check its requirements against the target firmware so a different compatible firmware can run it. An exact firmware identity match alone should not be required.

A song records musical work created with a performance. Multiple songs can use the same performance. Whether a song follows later edits to that performance is open.

These are distinct purposes. Each performance still uses the [same format when exported](0005-performance-export.md).
