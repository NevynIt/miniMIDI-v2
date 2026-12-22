# P-85 Wrap • R155 checkpoint

Use the Pocket panel with sound enabled. Hold the left pedal (CC67) or latch Commands. Tap A0 for Lower or B0 for Upper. Hold B5 and tap C6 through B6 to select a signature from five flats to six sharps, in fifths. Try F♯6 (G major), then play F4 to hear F♯4. Hold A♯0 and tap C1 through B2 to store both parts. Tap the preset alone to recall. The two scale menus also restore chromatic play.

On shorter controllers hold the eighth key from the right and use the lowest five and highest seven keys in order. With lights off, read the altered note labels and selection tick. Preview lights mark these in gold.

Following Jill’s P85-wrap-manual.pdf mode table, apply signature accidentals to natural keys. We keep black keys chromatic and transpose afterwards. Coincident pitches on one track share one note until the last release. Old presets default to chromatic. Values without Scale remain reserved for numeric routing.

Run `node test.cjs` for the controller model and `node lights.cjs` with Playwright and Chromium for the isolated panel, simulated MIDI events and computed strip colors. Pocket needs wrap.html, wrap.js and wrap-ui.js together. Full R155 integration and the remaining performance commands are pending.
