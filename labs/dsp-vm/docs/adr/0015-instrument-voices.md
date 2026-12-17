# Let each instrument allocate voices and publish their controls

This describes the standard allocator. [The instrument author chooses whether to use it](0027-let-instruments-interpret-their-inputs.md).

The Patchbay can deliver the same musical event to several instruments. Each instrument selects a patch, sets a polyphony limit, chooses its allocation policy and publishes the assigned voice's controls in predefined buffer cells. By default, an instrument buffer keeps these controls local to its voices. An explicitly shared buffer lets other instruments use them too. This lets a monophonic bass and a six-voice pad respond differently to one keyboard without putting either allocation policy into the Patchbay.

Each voice runs an independent instance of the chosen patch. A complex patch can contain several VM instances per voice. The six voices of a pad with two scripted parts per voice can therefore have twelve private register banks. They follow the [same clock and execution order](0010-single-core-patch-execution.md). Instruments and voices that explicitly use the [same shared buffer name](0019-link-named-buffers-at-installation.md) on one device see the same cells.

Process each event in order. Write the assigned voice’s note, velocity and gate before invoking its corresponding attack or release hook. Even if a release and a new attack leave identical values at the end of one frame, both hooks must run.

Voice allocation is configurable. By default, use a free voice first, then the voice that began releasing earliest, then the oldest held voice. Match releases to note identities so a late Note Off cannot silence a replacement.

A voice can declare itself finished after its tail ends. Skip that voice until its next assignment. Silence alone cannot signal completion because a voice may still modulate another patch. Allow continuous operation for such voices.
