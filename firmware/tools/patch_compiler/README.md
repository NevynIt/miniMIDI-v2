# Patch Compiler

**Owned state.** Source parsing, stable name resolution and package generation.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/tools/patch_compiler/` |
| Placement | Computer · host tool |
| Control | `compile(source, capabilities)` |
| Inputs | Editable routes, operators, DSP graph and target capabilities. |
| Outputs | Versioned patch package and source diagnostics. User copies it to SD or uses a maintenance transfer. |

## First implementation

Compile the first editable routes and native audio graph into a deterministic, versioned package for an explicit capability profile. Emit source-located errors.

## Acceptance fixture

Compile the same source twice and compare bytes. Load the valid package with Patch Loader. Reject an unknown operator, incompatible board role and a graph exceeding resource bounds.

## Related sequences

- [09 · Compile, import and reject a bad patch](../../../docs/firmware-atlas.html#import-patch/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/patch_compiler) · [All briefs](../../module-briefs.md)
