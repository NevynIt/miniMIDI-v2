# SD Store

**Owned state.** Media attachment, file handles and queued file transfers.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/sd_store/` |
| Placement | Base / Processing · service |
| Control | `open(), readChunk(), appendChunk(), sync(), close()` |
| Inputs | SD medium, bounded import/export requests or recorder chunks. |
| Outputs | Package chunks to Patch Loader; write results and media errors to Recorder. Owns filesystem calls and file I/O. |

## First implementation

Provide bounded file operations for patch import and audio recording. Translate filesystem and media errors into typed results at the service boundary.

## Acceptance fixture

A fake card stalls, fills and detaches during read, write and sync. The caller receives a bounded completion or error and media insertion admits a fresh handle generation.

## Related sequences

- [09 · Compile, import and reject a bad patch](../../../docs/firmware-atlas.html#import-patch/sequence)
- [15 · Record a performance to microSD](../../../docs/firmware-atlas.html#record-to-sd/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/sd_store) · [All briefs](../../module-briefs.md)
