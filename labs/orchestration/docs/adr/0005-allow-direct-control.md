# Let callers choose between MIDI and a direct call

Lua and patch authors can send a MIDI message or call a module's API directly. A routed message can pass through filters and reach the recording port. A direct call bypasses those steps. The developer chooses which consequences they want.

## Consequences

Changing Swing directly creates no implicit MIDI message or recording. A module can still expose its state through its own interface. Direct access may leave other state inconsistent. MIDI offers no automatic repair, replay or guarantee of notification for operations it never received.

The panel module manages the display. The Patchbay delivers the updates routed to it. An indication of the applied setting does not by itself create a performance gesture.
