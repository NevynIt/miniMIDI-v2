# Preserve short MIDI messages alongside instrument interpretation

The instrument host can interpret Note On with velocity zero as a release. Converting that message to Note Off before a program sees it loses information required for faithful passthrough. Give authors explicit access to the original short MIDI 1.0 messages alongside the [voice allocator](0015-instrument-voices.md), including the ability to implement their own note handling.

Keep the status byte, data bytes, message length, local input port, timing and order available through the [processing window](0022-expose-the-whole-window.md). Preserve distinct messages even when they have the same musical effect. This covers channel messages, short System Common messages and System Real-Time messages. Investigate variable-length SysEx separately. MIDI 2.0 remains open.

The program sees the messages delivered to its local inputs. After two keyboards merge into one input, identical messages on the same channel carry no hidden keyboard identity. Use two inputs when the distinction matters. This keeps programs independent of the physical rig. The existing rack tracks sources before any such merge.

Physical packet framing belongs to the transport. The internal record layout and the cost of making this information available remain experimental.
