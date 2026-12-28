# Five file types for the catalogue and device configurations

A hardware profile describes a board, peripheral or platform type, such as a Pico, OLED or DAC, including capabilities, constraints and meaningful choices. The configurator uses these reusable catalogue entries to build hardware designs.

A hardware design describes one device, including which boards were selected, their peripherals and actual or planned connections. Multiple firmware profiles can target that design.

A firmware profile describes the memory layout, available modules and operating configuration. Multiple racks can use one firmware profile.

A rack records which modules occupy the slots, their settings and the connections between them. The device can edit, save and recall it. Check its requirements against the target firmware so a different compatible firmware can run it. An exact firmware identity match alone should not be required.

A song records musical work created with a rack. Multiple songs can use the same rack. A song remembers the rack slot it was prepared for, such as slot 25. Replacing the rack stored in slot 25 changes what that reference resolves to. The song does not automatically copy or pin a revision. Keeping the library simple takes priority over reproducing every previous sound exactly.

A rack slot in storage is distinct from a module slot within a rack. Loading a song always leaves the active rack in place. If rack 28 is active and the song references slot 25, opening the song keeps 28 active. The reference is informational and never triggers automatic recall.

These are distinct purposes. Each rack still uses the [same format when exported](0005-performance-export.md).

Loading a rack never switches or installs firmware automatically. Compatibility is checked against the active firmware. The four device configuration levels are Hardware, Firmware, Rack and Song (Canzone in Italian). Rack replaces the earlier term “performance” to distinguish the instrument configuration from playing music.

Measure compatibility overhead before adopting a mechanism. Compare the same rack on its original firmware and a compatible variant against a prepared baseline. Separate dependency checks at load time (elapsed time, CPU, peak RAM and storage reads) from recurring audio processing (worst block time and missed deadlines). Test missing dependencies as well as successful loads. This is a validation requirement, not a measured result.

The primary concern is the footprint of the compatibility checker itself, even with playback stopped. Evaluate an optional checker loaded from SD into temporary RAM and released before activating the rack. Compare resident flash and RAM, temporary peak RAM including code and workspace, and load time against a resident implementation. Include the small resident checks needed to load the checker itself without depending on it. Measure the incremental cost over the existing loader. This is a proposal, not a requirement for SD on every device.

After opening a song, offer one explicit action to load the rack currently stored in the referenced slot and then reload the song. For example, with rack 26 active and slot 20 referenced, show “Load rack 20 and reload song”. Reload the song only after rack 20 loads successfully. This retrieves the slot's current contents, not a historical copy.
