# Map MIDI channels at the boundary of the rig

Jill wants keys and pads on one external cable to play separate instruments without coupling a patch to a controller’s channel numbers. Offer all sixteen channels on each external cable and highlight activity, including when a channel has no route. Map inputs to channel-neutral internal cables and assign fresh channel numbers at external outputs, allowing fan-out and merging in both directions.

An internal cable carries neither the original channel nor a hidden sender identity. Preserve separate paths where the distinction matters. Two merged C4 attacks on the same internal cable remain two events.

## Factory layout

For each new musical input, channel 1 plays instrument slot 1, channel 2 plays slot 2, and so on through 16. Put the drum kit in slot 10 and use the other slots for synths so the player can find the drums by muscle memory. Selecting an instrument for editing leaves these routes in place. A saved mapping takes precedence.

Show the sixteen assignments on two APC banks of eight. At factory startup load only the first instrument. Let players enable and disable individual instruments without losing the slot assignment or its wiring. A dedicated single-instrument mode can unload the previous sound when the player chooses another. See [installation and activation](0004-install-before-activation.md).

If an additional instrument cannot fit in memory, refuse the load and tell the player to disable another instrument. Keep the existing instruments playing and their routes intact. The player chooses which slots to free. This matters particularly on RP2040.

## System messages

Expose **System** alongside channels 1–16 on each external cable. It is a separately routable connection for messages without a channel. Clock, Start, Continue and Stop travel as ordinary MIDI events on internal cables, as agreed in [DSP questions 11 and 13](../../../dsp-vm/SCOPE.md). The [Clock Glow example](../../../dsp-vm/examples/clock.rack) takes clock and keys on separate MIDI inputs.

## MIDI Thru

Offer one action to connect an external input cable to an external output cable with channels 1–16 unchanged. This gives the same channel routing as sixteen one-to-one paths and lets the engine forward events directly without allocating sixteen internal cables. Use explicit mappings for channel changes and effects.

[DSP decision 26](../../../dsp-vm/docs/adr/0026-preserve-short-midi-messages-for-programs.md) describes the messages delivered to a program. Mapping deliberately discards channel identity. Keep other distinctions such as Note On with velocity zero versus Note Off, message order and timing.
