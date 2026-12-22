# Let players choose whether instruments can steal voices from one another

Jill wants a choice between predictable polyphony for each instrument and the flexibility to spend more voices on whichever part is busy. Offer fixed polyphony with stealing confined to the instrument, and shared polyphony where participating instruments can steal from one another. The [instrument allocator](../../../dsp-vm/docs/adr/0015-instrument-voices.md) handles local note replacement.

Hybrid mode protects a minimum for each instrument and lets active parts borrow the remaining capacity. For example, reserve two voices for bass and four each for piano and drums. On a sixteen-voice engine the parts can share six additional voices. Refuse guarantees that exceed the available capacity.

Voice stealing affects sounding notes only. Loading another instrument still follows the [memory refusal rule](0010-map-midi-channels-at-the-boundary.md#factory-layout). A late release for a stolen note must leave its replacement playing.
