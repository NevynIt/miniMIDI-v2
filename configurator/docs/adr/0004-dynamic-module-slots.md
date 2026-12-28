# Choose a module without rewiring its slot

The configurator can assign a fixed module or a dynamic selector to a slot. A dynamic slot keeps its configured connections while the player selects a compatible instrument, audio effect, MIDI effect or other module from a library in flash or on SD. The configurator specifies the initial choice and where to find it. APC, P85 and browser interfaces expose the same selection operation.

A possible general-purpose profile has 16 dynamic synth slots and prewired effects on inputs and outputs. A player can replace an echo with reverb or overdrive without changing the routing. This example sets neither a universal slot count nor a guarantee that all modules can run simultaneously.

A dedicated instrument is an equally important use case. It can start with all modules and routing fixed and be ready to play without any selection. Dynamic slots are optional.

The configurator verifies that the complete startup selection fits the target resources, including initial choices for dynamic slots. Later replacements require a resource check at load time. The configurator precomputes module requirements and saves them with the library. SD storage can hold extensive precomputed results provided the device can retrieve them quickly. Outside the audio processing loop, the device compares these results with the slot requirements and current resource availability. The selector shows only compatible modules that fit at that time.

The selected slot may fall silent during replacement while the rest of the instrument keeps running. Players normally make changes while paused. A seamless transition is not required.

After replacing modules, the player can save the complete modified performance as a new entry on SD directly from the device, without the configurator. Saving a performance does not change the configured startup choice.
