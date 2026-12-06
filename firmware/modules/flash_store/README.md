# Flash Store

**Owned state.** Durable generation and commit markers in reserved flash slots.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/flash_store/` |
| Placement | Base / Processing · maintenance |
| Control | `readLatestValid(), commit(activeRevision, quietLease)` |
| Inputs | Package bytes for the active revision; stopped-runtime lease; verified flash partition. |
| Outputs | Verified durable generation or error to Session; latest valid package to Patch Loader at restart. |

## First implementation

Persist the applied revision under a stopped-runtime lease using two reserved flash slots. Verify the new record before publishing its durable generation.

## Acceptance fixture

Inject a restart at every erase, program and commit-marker boundary. Boot chooses the newest complete valid generation or the previous valid copy and reports the result.

## Related sequences

- [11 · Save and recover after interrupted flash](../../../docs/firmware-atlas.html#save-recovery/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/flash_store) · [All briefs](../../module-briefs.md)
