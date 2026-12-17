# Let a filter inspect its entire input window

A filter program may inspect every ordered message in its current processing window before emitting anything. This lets an author play just the highest of three incoming attacks without first sounding the lower two. A program can still process the messages in order as they appear.

## Consequences

The same attacks grouped into different windows can produce different music. Preserve timing, order and window boundaries when reproducing a filter run in the workbench. A [MIDI take](0001-record-the-routed-input.md) still contains the events that reached its port.

Access to the whole window leaves its duration up to the host. Start the Pico experiment with one regular processing interval. Jill likes the musical possibilities of custom windows but wants to keep scheduling cheap. An author can try grouping messages across intervals using the program's own state. Configurable scheduling per patch remains an open idea.
