# Express the whole harmonizer in the filter program

The program consumes input messages and produces its own output messages. Every output note belongs to the program, including a C with exactly the same pitch, channel and velocity as an input C. A built-in dry path would duplicate that C or leak it into a chord that deliberately omits it.

The input gate controls the lifetime of the notes this harmonizer generates. For example, C on can produce D, F♯ and A on. When C off reaches the harmonizer, it generates the corresponding releases. The program must have enough state to release what it actually played, even across many processing windows.

Write the harmony in the filter language without harmony-specific C++. The experiment will establish how much the existing DSP virtual machine can do, including how to express the gate relationship. This decision leaves the instruction set and storage layout open.
