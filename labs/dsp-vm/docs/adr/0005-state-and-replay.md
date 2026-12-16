# Separate live processing from debugger replay

Pausing the audio thread to inspect a breakpoint would interrupt playback. Freeze an independent capture with the input, timed changes, program and starting state so the debugger can step, rewind and replay while audio continues.

On live code changes, preserve compatible, explicitly named state so delay tails can survive. Offer a clean restart. Keep the captured run tied to its original program even when the live program changes.
