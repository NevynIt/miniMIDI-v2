# Publishing miniMIDI Labs

[The public gallery](https://nevynit.github.io/miniMIDI-v2/) serves the root of the [gh-pages branch](https://github.com/NevynIt/miniMIDI-v2/tree/gh-pages). GitHub Pages deploys each push there. The sources and screenshots live on `main`. Refresh the gallery when a sync changes the browser builds, published artifacts or these pages.

Share [Studio in Italian](https://nevynit.github.io/miniMIDI-v2/studio/?lang=it) or [Studio in English](https://nevynit.github.io/miniMIDI-v2/studio/?lang=en). The [gallery](https://nevynit.github.io/miniMIDI-v2/?lang=it) and Studio share the language preference in this browser. On a first visit they follow the browser language, with English as the fallback. Use the selector next to the Studio logo to change languages during playback.

The Pages build embeds `studio-it.json` and `studio-language.js` in the published Studio HTML. Keep the catalog keys aligned with the English labels from the USB lab. Use the script for changing values such as bar numbers. Assembly, Lua source, terminal output, project data and the Pico drive image stay in their original form. The other instruments still use English controls.

The top-left miniMIDI link returns to this gallery. `navigation.py` adapts the headers in the published files. The authenticated labs have their own [index links](../../labs/AGENTS.md#return-to-the-labs-index).

The DSP-VM [sampler](../../labs/dsp-vm/sampler/README.md) runs at `dsp-vm/sampler.html`. The DSP web build compiles the Pico sampler to WASM and includes the shared mMedia indexer. Run `/opt/browser-venv/bin/python labs/dsp-vm/tests/showcase_sampler.py build/site` in the built source tree to exercise both instruments with offline stereo rendering. The demo files are generated locally.

The [mMedia sample browser](../../labs/mmedia/README.md) runs at `mmedia/`. When its sources change, [refresh and test the Vite snapshot](../../labs/mmedia/README.md#run-and-verify) before syncing. The gallery copies its HTML, scripts, stylesheet, cover sheets and notices without needing an npm registry. Demo instruments are generated in the browser. Keep personal samples and card files out of the release.

The build also compiles Switchback, APC Surfaces and Virtual Rig from the same source revision as Sequencer. It bundles [Jump to Nine](../../labs/sequencer/fixtures/r03/README.md) with its tested WebAssembly engine. Only the browser files and notices ship. The bench services, measurement logs and private recordings stay outside the gallery.

[APC Live](../../labs/apc-emulator/performance/README.md) uses the same C++ panel for the browser and the firmware previews. The gallery build runs `make live` to generate both the WebAssembly module and the offline HTML file. The drum grid and the 32-step editor open at `apc-emulator/live/#pads` and `apc-emulator/live/#brightness`. The two stock UF2 files come from the table in `labs/README.md`. The WeAct build has separate hardware requirements and stays in the lab guide.

[Eight bars, four boards](../../labs/apc-emulator/web/experiments/index.html) is a dated snapshot of 37 R9 experiments and 75 proposals. Open `apc-emulator/experiments/` in the gallery or `/minimidi/apc-emulator/experiments/` in Labs. The two lossless clips are synthetic offline renders of the R105 player at `64061fdd9210`. The browser loads them on Play. The artwork, poster and catalogue are static, with no bench or ledger access.

The [Glasshouse editor](../../labs/sequencer/r04/README.md) bundles the Sequencer WASM and an optional monitor for both paths. The [sweep viewer](../../labs/dsp-vm/r05/README.md) now builds with the [DSP collection](../../labs/dsp-vm/web/demos.html). The DSP build uses the pinned Studio archive for the native instrument demonstration. Run `node labs/dsp-vm/tests/demos.cjs http://127.0.0.1:8080/dsp-vm/ http://127.0.0.1:8080/` against the preview to exercise all DSP links and muted playback.

[extras.py](extras.py) extracts the Afterglow timeline and its optional local render from the USB workbench and lists UF2 downloads from the [stock-board table](../../labs/README.md#uf2-downloads). Check the UF2 family IDs when adding an image. The USB host builds need extra equipment and stay in the hardware guide. The three-tab Virtual Rig runs in one browser. Cross-browser rooms require the private server.

The [R9 wiring explorer](../../labs/probe-hub/wiring/README.md) at `probe-hub/wiring-explorer.html` opens the recorded four-board panel. The older `probe-hub/wiring.html` still covers the three-YD harness. The gallery builds the explorer directly from the reviewed wiring model, SVG drawings and editor sources. Visitors’ changes stay in their browsers.

[Crossing 1.5 Studio](https://nevynit.github.io/miniMIDI-v2/crossing-1.5/) uses the reviewed R181 browser build. Its [offline bundle with source and notices](demos/crossing-1.5/Studio-1.5.zip) has SHA-256 `d85705f47ce05483234b6e2d0962b051978bbcf5c71a110ad862fa55d605f466`. The online copy links to the existing bilingual Studio for Classic projects. The [R185 review](../../labs/patchbay/r185/README.md) records browser replay and hardware limits.

The [firmware architecture explorer](https://nevynit.github.io/miniMIDI-v2/firmware-architecture/) reads from the [checked-in design](../../firmware/architecture/explorer.html). Its supporting Markdown links open on GitHub.

### Browser snapshots

The [demo snapshots](demos/) let the gallery build offline while individual labs work on their next experiments. Refresh these from tested lab builds. Keep the original Labs home links in the snapshots. The Pages build rewrites them for the public gallery.

| Demo | Lab revision | Files to refresh, relative to the lab |
|---|---|---|
| Object Store | `fded665` | Run `bash web/build.sh`, then copy `web/build/index.html`. The public Night Keys link opens the mMedia player. The offline card ZIP stays outside Git. |

Stack Boot regenerates its models and two audio previews from the lab sources. Virtual Rig and Sequencer build their standalone pages from source too. Keep the Stack and Afterimage snapshots for the authenticated index.

## Build and preview

Run from the repository root on the host with Bash and the Labs Docker image installed. The offline build uses a Git bundle so the lab tools can read their pinned revisions. Only the files packaged under `build/site` leave the disposable container. It leaves the running labs alone.

```bash
set -eo pipefail
git fetch origin main
rev=$(git rev-parse origin/main)
site=$(mktemp -d)
git clone --single-branch --branch gh-pages --no-checkout git@github.com:NevynIt/miniMIDI-v2.git "$site"
git bundle create - refs/remotes/origin/main |
  docker run --rm -i --network none -u agent --cpus=6 --memory=10g \
    -e CMAKE_BUILD_PARALLEL_LEVEL=5 -e EMCC_CORES=5 \
    --entrypoint bash minimidi-labs:dev -ec '
    cd "$(mktemp -d)"
    cat > main.bundle
    git init -q
    git fetch -q main.bundle refs/remotes/origin/main
    git checkout -q --detach FETCH_HEAD
    bash docs/showcase/build.sh >&2
    tar -C build/site -cf - .
  ' | tar -C "$site" -xf -
git -C "$site" add -A
git -C "$site" diff --cached --stat
```

Preview the generated files with `python3 -m http.server 8080 --bind 127.0.0.1 --directory "$site"`. Open [the local gallery](http://127.0.0.1:8080/). Run `python3 docs/showcase/check.py http://127.0.0.1:8080/` with Playwright and Chromium to test both languages, the logo links and switching Studio during simulated playback. Stop the preview with Ctrl+C.

- Check the first visit starts muted. Choose **Enable sound** and try **Simulate Pico**, **Play here**, **Start show** and **Play**. Check sound and controls in a desktop browser.
- In mMedia, press **Play demo**, try the keyboard, close the player and compare the two SoundFonts. Reload `mmedia/#compare` and use the miniMIDI link to return.
- Open the workbenches. In Lua choose **Trace → Play Atlas**. In the probe simulator select a target and start debug. Check the browser console for missing files.
- Keep relative URLs under `/miniMIDI-v2/`. Probe Hub publishes the simulator, offline signal inspector and both wiring diagrams. Virtual Rig links directly to the self-contained rehearsals and patch views. The WebSocket MIDI room stays on the authenticated site. The physical workbench, camera, operator credentials, USB profile API and private proxy stay out of this build.
- Capture Studio’s `#covers` during simulation at 1220 px wide. For `sets-it.png`, translate the six `.subtitle` captions in the browser before capture. The three previews show the running demos at 1220 × 760.

## Release

Review the staged paths, then publish from the same shell. Skip this step if the staged diff is empty.

```bash
git -C "$site" commit -m "Refresh browser labs from $(git rev-parse --short "$rev")"
git -C "$site" push origin gh-pages
```

Check the [Pages deployment](https://github.com/NevynIt/miniMIDI-v2/actions?query=branch%3Agh-pages) and repeat the browser checks from the public gallery. Keep `.nojekyll`, the versioned DSP assets, companion files and licenses with the build.

## Prepare a GitLab Pages copy

Use the reviewed gallery output in a separate static project. The [GitLab Pages job](https://docs.gitlab.com/ci/yaml/#pages) checks the files and serves `public/` on the default branch. The template targets GitLab 17.10 or later. No Labs toolchain is needed on the runner.

From the source root, set `site` to the clean gallery build. The following commands only create local files.

```bash
site="${site:-$PWD/build/site}"
dest=$(mktemp -d)
cp docs/showcase/gitlab-pages.yml "$dest/.gitlab-ci.yml"
printf 'public/** -text\n' > "$dest/.gitattributes"
mkdir "$dest/public"
tar -C "$site" --exclude=.git -cf - . | tar -C "$dest/public" -xf -
(cd "$dest" && find public -type f -print0 | LC_ALL=C sort -z | xargs -0 sha256sum > SHA256SUMS)
printf 'Static GitLab project in %s\n' "$dest"
```

Keep the hidden configuration files and `SHA256SUMS` alongside `public/`. Preview with `python3 -m http.server 8080 --bind 127.0.0.1 --directory "$dest/public"` and run the same gallery checks. Hosted demo links resolve relative to the project root. A downloaded APC player opens the public miniMIDI gallery from its logo.

## Browser design tools and Circuit playback

The public build serves Hardware Designer, the Board Finder, setup wizard,
breadboard builds and the APC Standard workbench with Firmware Designer. The
wizard's compiler, project transfers, WebAssembly and UF2 downloads use static
files under the gallery path. The controller tabs and Web Tracks use an
in-browser MIDI connection. Web Tracks includes the upstream MIT-licensed
app and synthetic starter pack with their notices. The full Circuit Tracks player includes its
original demo and opens Packs from the listener’s computer.

[design.py](design.py) exports tracked web files from the reviewed checkout. It
keeps path-relative navigation and resolves the Standard planner alias to an
ordinary HTML file for static hosting. The public copy leaves the shared bench,
webcam, MIDI Room and authenticated Contracts routes in Labs.

## Page directory

The public build generates `directory.html` from the HTML files it packages. The
gallery header and the repository README link to it. The authenticated Labs
homepage uses the same layout, generated separately from live HTML. It starts
at the workbenches in `directory.py` and follows same-origin page links. Add a
seed to `LABS_PAGES` for routes exposed only through JavaScript or for a useful
direct entry into an app. Downloads and APIs remain available through their
workbenches.

During a Labs sync, run `python3 docs/showcase/directory.py --labs-origin
http://127.0.0.1:3000/minimidi/ /tmp/labs-index.html` from the host, passing the
local authenticated-origin request headers as JSON on standard input. For a new
migration use `--previous` with the old homepage to preserve links to detached
pages. Check the generated links before installing the page under the
authenticated Caddy index. Keep this generated private index out of the public
build.

The **By commit date** view lists the same destinations newest first, with a
short description for each. Dates are Git committer times in UTC for the last
commit touching the page's source or its tracked build input. Route aliases in
`timeline.py` connect generated URLs to those inputs. A page without a known
tracked source appears below the dated entries. Use `--revision` to select the
history matching the deployment when generating the index outside that checkout.
