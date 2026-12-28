# One C++ core across all targets

Use the same C++ core sources on microcontrollers, Android, Linux, Windows and the browser via WebAssembly. The core uses the same calls to save and load data everywhere. The hardware abstraction layer (HAL) mediates access to internal flash, SD, USB storage, host files and browser storage. Keep platform-specific code and media handling behind that boundary.

Reuse the [storage architecture](../../../firmware/architecture/04-storage-and-streaming.md) and [Object Store experiments](../../../labs/object-store/README.md). Verify with one unchanged C++ consumer that saves and reloads a rack and song across targets, checks restored state and handles unavailable storage. Existing experiments provide partial evidence. Full cross-platform parity remains to be demonstrated.
