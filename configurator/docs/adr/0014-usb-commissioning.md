# Commission a board from the computer over USB

A minimal resident firmware exposes at least serial communication over USB. Normal configuration and temporary RAM diagnostics require no external SWD probe. Aim for a few KiB and measure before claiming a size. The configurator selects the MIDI ports and audio channels exposed to the computer within target limits.

Investigate stable USB profiles. Keep the assigned vendor ID and board serial stable. Consider distinct allocated product IDs for incompatible host-visible layouts. This policy is provisional. Test Windows with A → B → A on the same board, changing MIDI cable counts and audio channels separately, then composite interface layout. Check actual ports, audio formats, serial reconnection and stale entries. The [USB lab](../../labs/usb-descriptors/README.md) reports Linux evidence only for this question.

References include [Microsoft USB IDs](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/standard-usb-identifiers), [USB serial numbers](https://learn.microsoft.com/en-us/windows-hardware/drivers/usbcon/usb-faq--introductory-level) and [TinyUSB interface guidance](https://github.com/hathach/tinyusb/discussions/1708).
