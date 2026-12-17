# Use a group as a node

Jill wants authors to be able to select connected nodes, expose chosen ports and controls, name the group and reuse it inside another graph. This lets a player pick up a complete instrument while its author can still open the wiring. A compatible native implementation can replace the group behind the same connections.

## Consequences

Keep the public ports and controls identifiable when someone reorganizes the inside of a group. A routing matrix can then edit a connection to the instrument without rewriting its private wiring. Authors publish musical controls, banks and actions. Each surface chooses a layout. [Changing the instrument in a slot](0004-install-before-activation.md) preserves compatible external connections.
