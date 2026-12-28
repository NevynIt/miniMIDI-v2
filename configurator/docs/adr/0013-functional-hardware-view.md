# Start with functional blocks

The first Hardware Designer view represents components as functional blocks with visible ports and connections. Physical placement constraints still apply where relevant. Photorealistic and augmented reality views are possible later additions, outside the first milestone.

Show a shared bus as a first-class element of the design. Connect each participant to that bus in its own role. Group the signals of each connection and let the user expand it to inspect individual signals and pin assignments.

For I²C, the processor acts as controller and the OLED as an addressed device. Other devices can join the same bus. Flag conflicting addresses among devices visible at the same time. Account for [isolated branches on the Base](../../../docs/product-guide/miniMIDI-v2.md#follow-the-i²c-tree) where addresses can repeat. For TDM, distinguish the clock source from followers and identify who transmits and receives on each data lane. Keep unresolved firmware slot assignments visible.

Each I²C component profile declares a fixed address or the addresses the component supports and how to select them. The designer checks the chosen address against other visible participants and suggests feasible alternatives. A fixed address cannot be reassigned in software.

The designer may suggest a connection or setting and explain why it fits. Apply a suggestion only after the user accepts it. Detecting a conflict does not authorize changing existing wiring or settings.

Users can lock connections that are physically wired. Preserve these locks when saving and reopening a design. Check locked connections for conflicts, but exclude changes to them from suggested solutions until the user unlocks them.

Use the [Probe Hub R9 wiring explorer](../../../labs/probe-hub/wiring/README.md) as a reference for assembly in the logical view. Let users trace a connection between endpoints, mark individual wires as connected and review completed and remaining work by component, signal or wire colour. A manual check records assembly progress without claiming an electrical test. Marking a wire as connected does not lock it. Unless the user explicitly locks it, the designer may suggest moving the wire. The user can decline without changing the design or the recorded wiring.

Among feasible suggestions, prefer those that move fewer wires already marked as connected. Keep alternatives available when they respect explicit locks.

Users can create their own component profiles in the configurator alongside predefined catalogue entries. Start with a simple YAML editor for component profiles, with templates, validation and a graphical preview.

## Compatibility belongs to the format

Both component profiles and hardware designs use documented YAML. The block diagram and the text editor read and update the same hardware design. A user or another tool can interpret and edit the file without the graphical editor. No essential configuration may live only in editor state.

Verify both directions. Edit an existing connection in YAML, reopen the diagram and check its endpoints. Change the connection graphically, save and read the YAML independently. Unrelated settings, wiring locks and assembly progress must survive.

## Composite components

The author chooses which ports to expose. The normal design view hides internal parts and wiring. Validation traverses every nested component and checks internal and external connections together. For example, an OLED hidden inside a component still occupies its address on an exposed I²C bus. A conflicting external device must be reported even when the component is collapsed.
