# Browser rehearsal

| Claim | Play it | Evidence |
| --- | --- | --- |
| First sound | Open from a clean browser, play C and start the pattern. Switch to USB. | Headless Chromium screenshots, rendered stereo waveform, meters, note log, audio thread errors |
| Routing | Toggle pads twice, switch matrix, diagram and list. Drag a cable. Apply, cancel and undo several changes. | Same connections across all views. Draft changes wait for Apply. Reload and round-trip JSON. |
| Two separate taps | Capture the dry keyboard, then route the chord to Recorder. Replay once. | Compare note numbers, order, counts at Recorder and Synth 1 |
| Chains | Change synth sound. Add, reorder, mute and remove MIDI and audio inserts. | Correct control order, changed output, unaffected routes |
| Feedback | Run Feedback. Play C. Engage Panic, repair wiring, Resume. Try unplug and wrong device. | Delayed pad, pending pad, zero waveform while held, new notes only |
| Group | Start the kit, change snare delay, repatch Room R to USB 4, limit matrix to Kick and Snare. | Slot cables move independently. Room readback survives collapse. |
| Time | Run Seven events at 48 and 64 frames. Exercise a 16-step rest. | CC74 values 32, 96, 48, release then attack at one offset |
| Portable | Narrow viewport and keyboard shortcuts, disconnected file, HTTP and nested base paths | Main actions fit, no external request or hardware permission, no uncaught errors |

Exploratory checks include an invalid patch followed by a good edit and a route over a missing TDM link. The server exposes only published workbench files.
