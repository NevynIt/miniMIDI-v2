# Unison browser acceptance

Run the built file with networking disabled. Repeat on the existing lab server with Chromium muted and Web Audio routed to a silent sink. Keep all input synthetic.

| Exercise | Check |
| --- | --- |
| Open Unison from Patchbay and directly | The existing editor starts. The symbol and wordmark link back to /minimidi by pointer and keyboard. The downloaded page matches the build. |
| Latch two pads, inject, switch, inject, release either player first | Two voices. Duplicate before the switch, stale after. The fader follows the drive, one voice survives and the last release clears it. |
| Hold A and L, switch back twice, release, hit Escape and Resume | Independent keys, no unwanted retrigger or sticky latch. Panic clears both, no restart on Resume. |
| Step, scrub, use event rows and play the demo | Exact slots and frames despite slower playback. Scrubbing cannot remove a live note. A demo can stop, finish normally or be interrupted by Panic. |
| Select all nine cases | Check the observed event rows and exported mono WAV against the native result. Compare both downloadable fixtures. Inspect rejected mixer, lost release, delayed and overtaken releases, detach and Panic. |
| Inspect desktop and narrow phone images, open the event log | All controls fit. Inactive, held, replaying and paused states are distinguishable. Only the table may scroll horizontally. No failed requests or uncaught errors. |
