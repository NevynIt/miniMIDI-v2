# Contain live faults and keep the audio clock running

A fault can follow writes that other patch instances have already consumed. In Debug, stop the interconnected machine together and expose the failing state. In Live, the browser and Pico must follow the same bounded recovery policy in the portable DSP engine, even if the listener hears a glitch.

Bound execution, stack use and memory access. A bad program may fail, but it must not hang or crash the engine or access another instance's private state. Let unrelated patches continue. The host can capture diagnostics independently. Correcting a broken program is the author's responsibility.

On a fatal VM fault, disable the failing VM instance. Do not retry it on the next sample or block. Other instances of the same program remain eligible to run. When the allocator assigns a new note to that voice, the disabled VM may start fresh with clean private state. A VM outside a voice stays disabled until explicitly reloaded.

Intentional shared state allows a bad value to propagate. A reader can consequently fault too, subject to the same containment rules. There is no requirement to undo shared writes, keep a backup machine or repeatedly restart a broken program.
