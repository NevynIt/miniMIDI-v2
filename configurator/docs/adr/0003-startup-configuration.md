# Firmware supplies the default startup rack

The configurator specifies what starts at boot as part of the firmware configuration installed in flash. By default each restart loads the rack specified by the configurator. The player can explicitly select another available compatible rack for subsequent boots without changing the firmware. This persistent selection is separate from loading or saving a rack. Switching setups or editing a rack during a session does not implicitly change the startup configuration.

If the configured startup requires a missing card, follow the [card-independent recovery decision](0002-card-independent-recovery.md).

The configurator prepares complete configurations for both delivery paths. It can install one directly over serial or export it as a file for later installation from storage such as an SD card. Exporting or copying the file does not change startup. Once a complete configuration replaces the application in flash, its startup choice takes effect on subsequent boots, just as with serial installation. The [separate confirmation](0001-setup-selection.md) applies before rewriting flash from SD.

Store user preferences, including the selected startup rack, on SD when available. Keep the firmware default independent of the card. Do not automatically write user preferences to internal flash. The explicit no-card mapping save remains a separate choice.
