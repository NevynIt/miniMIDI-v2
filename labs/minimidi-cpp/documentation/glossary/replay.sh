#!/usr/bin/env bash
# Run from the library checkout. Render privately with the site's own generator.
set -euo pipefail
cd "$(dirname "$0")/../.."
work=$(mktemp -d documentation/glossary/.render.XXXXXXXX)
trap 'rm -rf "$work"' EXIT

# Check the printed lesson and its one-change variation.
sed -n '/^```cpp$/,/^```$/p' STYLE.md | sed '/^```/d' > "$work/lesson.cpp"
for offset in -1 0; do
    sed "s/track.read(-1)/track.read($offset)/" "$work/lesson.cpp" |
        c++ -std=c++17 -Wall -Wextra -Werror -pedantic -Iinclude -x c++ - -o "$work/lesson"
    value=$("$work/lesson")
    echo "Offset $offset printed $value"
    if [[ $offset == -1 ]]; then test "$value" = 12000; else test "$value" = 0; fi
done

# Redirect only the final HTML write. Leave the published page and assets alone.
PYTHONPATH="documentation:${PYTHONPATH:-}" python3 -B - "$work" <<'PY'
from pathlib import Path
import runpy
import sys
from unittest.mock import patch

output = Path(sys.argv[1]) / 'index.html'
write = Path.write_text

def redirect(path, *args, **kwargs):
    if path.resolve() == Path('web/index.html').resolve():
        path = output
    return write(path, *args, **kwargs)

with patch.object(Path, 'write_text', redirect):
    runpy.run_path('documentation/build_site.py', run_name='__main__')
assert output.is_file()
PY

node - "$work" <<'JS'
const {chromium} = require('playwright')
const assert = require('node:assert/strict')
const entries = require('./documentation/glossary/entries.json')
const path = require('node:path')
const base = 'https://pilot.invalid/'

async function check(browser, width) {
  const page = await browser.newPage({viewport:{width,height:800},hasTouch:width<600})
  page.setDefaultTimeout(3000)
  await page.route('**/*', route => {
    const url = route.request().url()
    if (url === base) return route.fulfill({path:path.resolve(process.argv[2],'index.html')})
    if ([base+'site.css',base+'site.js'].includes(url))
      return route.fulfill({path:path.resolve('web',path.basename(url))})
    return route.abort()
  })
  await page.goto(base+'#concepts')
  for (const e of entries) {
    const anchor = page.locator('#concepts .grid a[href="#'+e.id+'"]')
    await anchor.scrollIntoViewIfNeeded()
    if (width < 600) await anchor.tap()
    else await anchor.focus()
    const popup = page.locator('#popup')
    await popup.waitFor()
    assert.equal(await popup.locator(':scope > p').innerText(),e.preview)
    const labels = {cpp:'C++',music:'Music',architecture:'System design',memory:'Storage and access',audio:'Audio',scheduling:'Timing'}
    assert.equal(await popup.locator('strong').innerText(),e.name+' · '+labels[e.context])
    assert.equal(await popup.locator(':scope > a').getAttribute('href'),'#'+e.id)
    assert(await popup.evaluate(p=>p.scrollWidth<=p.clientWidth),e.id)
    await page.keyboard.press('Escape')
    await popup.waitFor({state:'hidden'})
  }
  await page.goto(base+'#glossary')
  await page.locator('#glossary').waitFor()
  for (const e of entries) {
    const article = page.locator('#'+e.id)
    const text = await article.innerText()
    if (e.aliases.length) assert(text.includes('Also called · '+e.aliases.join(' · ')))
    for (const part of [e.preview,e.explanation,...e.examples]) assert(text.includes(part),e.id)
    if (process.env.READ_ENTRIES && width===1200) console.log(text)
  }
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
  console.log(width, entries.length, 'rendered entries and previews passed')
  await page.close()
}

;(async()=>{
  const browser = await chromium.launch({args:['--no-sandbox']})
  try { for (const width of [1200,375]) await check(browser,width) }
  finally { await browser.close() }
})().catch(err=>{console.error(err);process.exitCode=1})
JS
