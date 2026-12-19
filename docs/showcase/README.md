# Publishing miniMIDI Labs

[The public gallery](https://nevynit.github.io/miniMIDI-v2/) serves the root of the [gh-pages branch](https://github.com/NevynIt/miniMIDI-v2/tree/gh-pages). GitHub Pages deploys each push there. The sources and screenshots live on `main`. Refresh the gallery when a sync changes the browser builds, published artifacts or these pages.

## Build and preview

Run from the repository root on the host with Bash and the Labs Docker image installed. The build uses a clean Git archive, a disposable container with networking disabled and a fresh checkout for the generated files. It leaves the running labs alone.

```bash
set -eo pipefail
git fetch origin main
rev=$(git rev-parse origin/main)
site=$(mktemp -d)
git clone --single-branch --branch gh-pages --no-checkout git@github.com:NevynIt/miniMIDI-v2.git "$site"
git archive "$rev" LICENSE labs docs/showcase docs/firmware-atlas.html |
  docker run --rm -i --network none -u agent --entrypoint bash minimidi-labs:dev -ec '
    cd "$(mktemp -d)"
    tar -xf -
    bash docs/showcase/build.sh >&2
    tar -C build/site -cf - .
  ' | tar -C "$site" -xf -
git -C "$site" add -A
git -C "$site" diff --cached --stat
```

Preview the generated files with `python3 -m http.server 8080 --bind 127.0.0.1 --directory "$site"`. Open [the local gallery](http://127.0.0.1:8080/). Stop the preview with Ctrl+C.

- Start **Simulate Pico**, **Play here**, **Start show** and **Start audio**. Check sound and controls in a desktop browser.
- Open the workbenches. In Lua choose **Trace → Play Atlas**. In the probe simulator select a target and start debug. Check the browser console for missing files.
- Keep relative URLs under `/miniMIDI-v2/`. Publish the simulator only. The physical workbench, camera, operator credentials, USB profile API and private proxy stay out of this build.
- The cover strip is a screenshot of Studio’s `#covers` during simulation. The three previews show the running demos at 1220 × 760.

## Release

Review the staged paths, then publish from the same shell. Skip this step if the staged diff is empty.

```bash
git -C "$site" commit -m "Refresh browser labs from $(git rev-parse --short "$rev")"
git -C "$site" push origin gh-pages
```

Check the [Pages deployment](https://github.com/NevynIt/miniMIDI-v2/actions?query=branch%3Agh-pages) and repeat the browser checks from the public gallery. Keep `.nojekyll`, the versioned DSP assets, companion files and licenses with the build.
