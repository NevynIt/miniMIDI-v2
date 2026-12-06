# Resource Plan

**Owned state.** Resource allocation and collision checks per target.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/resource_plan/` |
| Placement | Base / Processing · startup |
| Control | `allocate(profile, inventory, requestedInstances)` |
| Inputs | BoardProfile pin and controller tables, discovered hardware, endpoint demands. |
| Outputs | Instance leases for GPIO, selected I²C devices, PIO/DMA and audio lanes; typed collision/capacity errors. |

## First implementation

Validate profile-derived GPIO functions, I²C paths, PIO/DMA and assigned audio lanes before handing out instance leases. Return the conflicting resource and owners when an assignment fails.

## Acceptance fixture

A fixture instantiates two Pixel Outputs and two selected UI paths on Four-slot Base. Reusing an exclusive pin, exceeding PIO capacity or duplicating a TDM slot produces the matching rejection.

## Related sequences

- [08 · Boot safely and discover a stack](../../../docs/firmware-atlas.html#cold-boot/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/resource_plan) · [All briefs](../../module-briefs.md)
