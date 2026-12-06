# Patch Loader

**Owned state.** Bounded inactive plan arena while validating a package.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/patch_loader/` |
| Placement | Base / Processing · service |
| Control | `prepare(bytes, targetCapabilities), discard(stagedId)` |
| Inputs | Package bytes from storage or maintenance transfer; operator versions, budgets and available resources. |
| Outputs | PreparedPatch or structured errors to Session. Staging preserves the active plan. |

## First implementation

Validate package lengths, versions, checksum, operator types, memory and endpoint bounds. Prepare a complete plan in an inactive arena.

## Acceptance fixture

Feed valid, truncated, corrupt, wrong-version and over-budget packages to the same loader. A valid package remains staged after media removal. Each invalid package preserves the playing revision.

## Related sequences

- [09 · Compile, import and reject a bad patch](../../../docs/firmware-atlas.html#import-patch/sequence)
- [11 · Save and recover after interrupted flash](../../../docs/firmware-atlas.html#save-recovery/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/patch_loader) · [All briefs](../../module-briefs.md)
