# Browser checks

Use muted Chromium on file and localhost, with Web Audio directed to the silent sink. No physical connections or live inputs.

| Action | Expected evidence |
| --- | --- |
| Open the standalone page offline | No automatic playback or network dependency. A shows C4 held at 2253 and B shows clear. |
| Play A then B, solo both by key, interrupt and resume | At most one monitor stream. Panic stops playback and latches. Resume stays idle. |
| Change delay from zero through 28 slots and lose the release | A fails after the pedal passes. B holds through the exact deadline, then reports expiry. Losing the release exposes a gap. Reset restores the first score. |
| Scrub, step and jump to a log row | Displayed slot, frame and ownership agree with the selected event. |
| Play both cross-link examples and inspect all 17 scores | Compare 34 downloaded WAV payloads with the saved native digests. Check the replay fixture, applied order, each queue and the other player's timing. |
| Open the hosted page by link and directly | The existing editor and Unison are accessible. The symbol or keyboard on the wordmark returns to /minimidi. The download matches the standalone build. |
| Inspect the initial page, open log, Panic and phone layouts | Waveforms, text and selectors fit from 320 to 1366 pixels. Only the table may scroll horizontally. No page errors. |
