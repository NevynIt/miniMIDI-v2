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

## Typed port experiments

Explore [offline authoring](../../../labs/orchestration/PLAY.md#bring-the-workshop-with-the-instrument) using the browser, device SD and available assembly tools. Keep signal types and directions distinct from channel counts, event counts and knobs. Prepare a composite with its selected public ports. The same published connections should work with a compatible native implementation. Installing the result leaves the current selection alone.

## Acceptance fixture

Compile the same source twice and compare bytes. Load the valid package with Patch Loader. Reject an unknown operator, incompatible board role and a graph exceeding resource bounds.

## Related sequences

- [09 · Compile, import and reject a bad patch](../../../docs/firmware-atlas.html#import-patch/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/patch_compiler) · [All briefs](../../module-briefs.md)
