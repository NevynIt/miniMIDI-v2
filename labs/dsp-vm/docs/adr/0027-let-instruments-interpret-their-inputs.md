# Let each instrument decide how to interpret its inputs

An instrument can use the rhythm from one player and the pitches from another. A harmonizer may need the whole held chord before it can choose even one output note. Automatically assigning every incoming note to a voice would make those choices for the author.

The instrument's VM code, compiled components or a combination of both decide what each input means. [Voice allocation](0015-instrument-voices.md) and [CC bindings](0004-headless-parameters.md) are optional parts of that design. The Patchbay connects the published ports. It has no role in choosing voices or interpreting the music.

## Consequences

- The instrument can merge inputs, interpret them independently, process the whole chord or distribute work across voices. The author decides where each calculation runs. A six-voice limit alone tells us nothing about how many times a MIDI filter runs.
- Offer the [standard allocator](0015-instrument-voices.md) as a compiled component with its gate, pedal, voice assignment and release behaviour. An author can also write the allocator in assembly, interpret the [original messages](0026-preserve-short-midi-messages-for-programs.md) and explicitly trigger and release individual voices.
- A CC reaches every matching binding on the path the author chose. A program reading CC64 can give it a musical meaning of its own without also engaging sustain.

The [rack](../../src/rack.cpp) retains direct parameter bindings and standard instrument handling for existing patches. [Split](../../examples/split.rack) uses explicit voice numbers. [Strum](../../examples/strum.rack) combines independent keyboards before handing a chord to the standard allocator.
