# Commission a board from the computer over USB

A minimal resident firmware exposes at least serial communication over USB. Normal configuration and temporary RAM diagnostics require no external SWD probe. Aim for a few KiB and measure before claiming a size. The configurator selects the MIDI ports and audio channels exposed to the computer within target limits.

Keep the assigned vendor ID and board serial stable. The configurator assigns the product ID deterministically from the host-visible USB profile within the allocated PID range. The same profile gets the same PID across builds. Distinguish incompatible profiles and detect collisions rather than silently reusing an ID. Which changes require distinct PIDs remains to be tested. Test Windows with A → B → A on the same board, changing MIDI cable counts and audio channels separately, then composite interface layout. Check actual ports, audio formats, serial reconnection and stale entries. The [USB lab](../../labs/usb-descriptors/README.md) reports Linux evidence only for this question.

References include [Microsoft USB IDs](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/standard-usb-identifiers), [USB serial numbers](https://learn.microsoft.com/en-us/windows-hardware/drivers/usbcon/usb-faq--introductory-level) and [TinyUSB interface guidance](https://github.com/hathach/tinyusb/discussions/1708).

## Interaction during normal operation

The USB serial connection is a general interface for the computer or browser. In addition to commissioning, it supports live interaction with the running instrument. A user should be able to script complex controls dynamically. A small resident serial interface can invoke the [shared dynamic loader](0011-shared-module-loader.md) to load Lua on the device when requested. Basic serial commands work without Lua. The interpreter need not occupy RAM when unused. Keep Lua variables and functions alive across commands in the same interactive session. Unload the interpreter when the user explicitly closes the session. Automatic closure is allowed only under memory pressure after prolonged inactivity. Idle time alone does not end a session.
