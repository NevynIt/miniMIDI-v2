#!/bin/bash
# Check the delivered R114 launcher and the R115 kit on the curated volume.
set -euo pipefail
cd "$(dirname "$0")"
d=$(realpath "$1")
sed -e '/^    assert.match(await p.textContent(.*SIMCARD/c\
    await p.waitForSelector("#cardPlay");\
    assert.match(await p.textContent("body"),/N8-C5/);\
    if(await p.getAttribute("#sound","aria-pressed")!=="true")await p.click("#sound");\
    await p.click("#cardPlay");\
    await p.waitForFunction(()=>meter.nonzero);\
    await p.click("#sound");' \
    -e 's/synthetic marker/curated sample/' ../r114/browser.cjs > "$d/launch.cjs"
node "$d/launch.cjs" "$d" "${2:-}"
