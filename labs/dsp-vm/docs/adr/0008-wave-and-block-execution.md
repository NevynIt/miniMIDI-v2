# Keep explicit wave timing alongside block operations

Separate sampling from advancement so a program can read the same phase twice, skip a step or advance several times. Also provide a combined sample-and-advance instruction and whole-buffer operations to reduce dispatch overhead. Support setup, attack, release, stop, block, sample, advance and custom entry points, skipping absent hooks.

Generalize Jill’s four user instructions to registered native operations compiled into a target. Resolve names to numeric IDs at assembly time and reject unavailable operations before activation. Account for the work of native calls and buffer lengths in execution limits.
