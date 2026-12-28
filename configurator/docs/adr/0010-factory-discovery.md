# A ready-to-play factory configuration for the miniMIDI Base

Ship the original Base with a standard firmware configuration that discovers supported expansion boards and exposes their functions without requiring the configurator. Use the same configuration model for optional additions and optimized replacements.

A firmware profile can provide for optional boards up to a declared capacity. Assign their logical audio channels deterministically. When a codec is absent its channels remain unavailable and other channels keep their identities. The assignment key is open.

Three or four codecs illustrate the desired flexibility. They are not verified simultaneous capacities. Validate [shared codec framing and output enables](../../../docs/firmware-research/08-tdm-peer-transport.md) separately from discovery.

For the original Base, the configurator defines the supported expansion options independently of which boards are fitted at a given startup. This lets one installed configuration serve several physical arrangements. Other targets need not implement this discovery model.
