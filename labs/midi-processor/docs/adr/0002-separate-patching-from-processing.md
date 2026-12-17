# Separate patchbay connections from filter programs

The patchbay connects ports. A MIDI filter is a programmable node with its own state and potentially several inputs and outputs. The program chooses what to emit and where to send each result among its outputs. The patchbay connects those outputs to destinations in the rig. The player can reuse the program, chain filters and record either side of a connection.

## Consequences

The patchbay can carry the output of an [entirely programmed harmonizer](0004-program-the-whole-harmonizer.md) without understanding its musical rules. A direct connection around a filter and passthrough inside a connected filter can produce the same notes at a destination. Only the connected filter sees the incoming performance through that path.

Jill proposed a single output stream with a local port number on each message. The router could translate those numbers into actual destinations. Compare that with separate buffers per output. The port representation and processing schedule remain experimental.
