# R9 wiring explorer

For hardware use the [current port map and operating instructions](../../environment/BENCH.md).

Open **Wiring** in Probe Hub. The starting view shows the underside of a real miniMIDI panel, with the RP2350B at the top and the probe at the bottom. A drives the local peripherals. B connects through the black hub, C has its own computer connection and D is a compute Zero. The optional line DAC is hidden at first.

## Try it

1. Choose **Trace GP3**. The green clock lead from A reaches the lower B strip on White. B6 is one possible hole in that group. **Show both** frames the pair.
2. Toggle **All traces** to isolate one pair. Turn **Guesses** off to keep only recorded pairs. Dashed paths indicate inferred endpoints. A checkmark records a connected lead even when its exact destination is still unknown.
3. **Confirm guess** saves the proposed pair. **Undo** restores the previous state. Select a hole to edit its strip or a pin to change its colour. **Wiring map** offers multiselect filters and the original reference routes.
4. **Save backup** downloads JSON for **Open**. **More…** also offers CSV, an editable HTML copy and a way to restore the embedded example. Back up changes before changing browser or site. **Enable sound** turns on short local notes for pin selections.

The eight hand checks describe this panel. The right-hand PIO socket feeds the black hub directly from external 5 V. The reference circuit includes a protected switch that is absent from the recording. The editor cannot establish electrical safety. It has no connection to a probe, webcam or board.

## Build from the repository root

Python 3 builds one offline HTML file from a fixed set of sources. The normal static server also builds it on startup. The independent edition links the wordmark to the public miniMIDI gallery. The authenticated and gallery builds use their own menu links.

~~~sh
python3 labs/probe-hub/tools/wiring.py --standalone build/wiring-explorer.html
python3 labs/probe-hub/tools/wiring.py --gitlab build/wiring-pages.zip
~~~

For a separate [GitLab Pages project](https://docs.gitlab.com/user/project/pages/), extract the archive at the project root and include the hidden CI file. The archive contains only the Pages job, the HTML and the licence. The [job](gitlab-ci.yml) uses the [GitLab 17.10+ publish directory](https://docs.gitlab.com/ci/yaml/#pagespublish) and runs on the default branch. The miniMIDI repository’s own CI is unchanged.

## Source and checks

- [example.json](example.json) holds the recorded colours, 138 checks, strip labels and edits. The observations and pin groups in [model.json](model.json) supply the rest of the panel record. The exported JSON combines both.
- [pins.json](pins.json), [lines.json](lines.json), [groups.json](groups.json) and [routes.json](routes.json) describe the reference plan. Keep existing lead IDs and reference endpoint keys stable when revising it.
- [map.svg.in](map.svg.in) names the vector layers and contact glyphs in [art](art/). [app.js](app.js) draws the recorded and suggested endpoints separately. The builder embeds the shared [sound control](../tools/preview.js).
- The public bundle uses reviewed sources only. A visitor’s exported HTML or JSON can include private wiring and notes.

Run the browser checks in the Labs container. Chromium runs muted.

~~~sh
export PLAYWRIGHT_BROWSERS_PATH=/opt/playwright
/opt/browser-venv/bin/python labs/probe-hub/tests/browser_wiring.py
/opt/browser-venv/bin/python labs/probe-hub/tests/browser_sound.py
~~~
