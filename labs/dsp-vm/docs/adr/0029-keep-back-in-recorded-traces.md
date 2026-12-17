# Keep Back in recorded traces

A live step can perform an external action. Restoring VM memory cannot retract a note from a synthesizer or undo a command already accepted by another module. Step forward in a paused performance. Offer Back only when inspecting a recorded trace.

The host can [reconstruct an earlier instruction](0011-host-trace-branches.md) from a checkpoint. Seeking and rebuilding state must never resend external actions. Replay shows simulated actions by default. Auditioning through a real output requires an explicit choice.

When a musician pauses at a breakpoint, opening an earlier event for inspection leaves the live machine at that breakpoint. Keep trace navigation and edits in the recording. Returning to the performance resumes at the live stop, regardless of the trace cursor.
