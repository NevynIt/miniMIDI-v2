// Exercise the mount without publishing a checkout or starting a server.
const {chromium} = require('playwright')
const assert = require('node:assert/strict')
const path = require('node:path')
const base = 'http://localhost:8114/minimidi/cpp/'
async function test(browser, mobile) {
  const page = await browser.newPage({viewport:{width:mobile?375:1240,height:800},hasTouch:mobile})
  page.setDefaultTimeout(3000)
  const errors = []
  page.on('pageerror', e => errors.push(e.message))
  await page.route('**/*', route => {
    const url = route.request().url()
    if (!url.startsWith(base)) return route.abort()
    return route.fulfill({path:path.resolve('web',url.slice(base.length)+(url.endsWith('/')?'index.html':''))})
  })
  await page.goto(base)
  assert.equal(await page.locator('header a').first().getAttribute('href'),'/minimidi')
  assert.deepEqual(await page.evaluate(() => {
    const ids = [...document.querySelectorAll('[id]')].map(n=>n.id)
    return [...ids.filter((id,i)=>ids.indexOf(id)!==i),
      ...[...document.links].filter(a=>a.origin===location.origin && a.hash && !document.getElementById(decodeURIComponent(a.hash.slice(1)))).map(a=>a.hash)]
  }),[])
  assert.equal(await page.locator('section[id$=".hpp"] article').count(),759)
  // Check visible articles by stable destination, including both publish overloads.
  const article = name => page.locator('section[id$=".hpp"] article[data-title="'+name+'"]')
  const track = article('minimidi::Track')
  await page.goto(base+'#'+encodeURIComponent(await track.getAttribute('id')))
  await track.waitFor({state:'visible'})
  assert.doesNotMatch(await track.innerText(), /Return value/)
  assert.equal(await track.locator('[data-api="templates"]').count(),3)
  assert.equal(await track.locator('[data-api="parameters"]').count(),0)
  assert.equal(await article('minimidi::Track::Transfer').locator('[data-api="templates"]').count(),1)
  assert.equal(await article('minimidi::Track::operator=').locator('[data-api="returns"]').count(),0)
  const publish = article('minimidi::storage::Revision::publish')
  assert.equal(await publish.count(),2)
  for (const entry of await publish.all()) {
    await page.goto(base+'#'+encodeURIComponent(await entry.getAttribute('id')))
    await entry.waitFor({state:'visible'})
    const deleted = /\s*=\s*delete/.test(await entry.locator('pre').first().innerText())
    assert.equal(/\breturns\b/.test(await entry.innerText()),!deleted)
  }
  assert.doesNotMatch(await article('minimidi::processing::Prepare').textContent(),/\breturns\b/)
  await page.goto(base+'#start')
  const term = page.locator('#start .term').nth(1)
  const popup = page.locator('#popup')
  if (mobile) await term.tap()
  else {
    await term.hover()
    await popup.hover()
    await term.focus()
    await page.keyboard.press('Tab')
  }
  assert(await popup.isVisible())
  await page.keyboard.press('Escape')
  assert(await term.evaluate(a=>document.activeElement===a))
  assert(await popup.isHidden())
  await term.click()
  await popup.locator('button').click()
  assert(await popup.isHidden())
  await term.click()
  await page.locator('header').click({position:{x:2,y:2}})
  assert(await popup.isHidden())
  await page.uncheck('#auto')
  await term.click()
  await page.waitForSelector('#audio-block:visible')
  const search = page.locator('input[type=search]')
  await search.fill('slot')
  for (const id of ['audio-block','memory-slot']) assert(await page.locator('#results a[href="#'+id+'"]').isVisible())
  await search.fill('minimidi::Track::advance')
  await page.locator('#results a').first().click()
  await page.waitForSelector('article:target:visible')
  await page.reload()
  await page.waitForSelector('article:target:visible')
  assert.equal(await page.locator('article:target h2').innerText(),'minimidi::Track::advance')
  assert.deepEqual(await page.evaluate(() => {
    const wide = []
    for (const section of document.querySelectorAll('section')) {
      section.hidden = false
      if (document.documentElement.scrollWidth>innerWidth) wide.push(section.id)
      section.hidden = true
    }
    return wide
  }),[])
  await page.goto(base+'#class-Track')
  await page.locator('[id="class-Track"] a[href="#annotated"]').click()
  assert(await page.locator('#annotated pre').isVisible())
  await page.goto(base+'#downloads')
  for (const file of ['include/minimidi/windows.hpp','miniMIDI.tar.gz']) {
    const bytes = await page.locator('#downloads a[href="./'+file+'"][download]').evaluate(async a => {
      const response = await fetch(a.href)
      return Array.from(new Uint8Array(await response.arrayBuffer()))
    })
    assert.deepEqual(Buffer.from(bytes),require('node:fs').readFileSync('web/'+file))
  }
  await page.goto(base+'#tutorials')
  await page.locator('#tutorials a[href="./demo/"]').click()
  await page.waitForSelector('#play:enabled')
  assert.deepEqual(errors,[])
  await page.close()
}
;(async()=>{
  const browser = await chromium.launch({args:['--no-sandbox','--allow-file-access-from-files']})
  try {
    await test(browser,false)
    await test(browser,true)
    // Give local assets a shared file origin for HTML download behavior.
    const fs = require('node:fs')
    const page = await browser.newPage()
    await page.goto(require('node:url').pathToFileURL(path.resolve('web/index.html')).href+'#downloads')
    for (const a of await page.locator('#downloads a[download]').all()) {
      const file = await a.getAttribute('href')
      console.log(file)
      await page.reload()
      const pending = page.waitForEvent('download',{timeout:5000})
      await a.click()
      const d = await pending
      assert.deepEqual(fs.readFileSync(await d.path()),fs.readFileSync(path.resolve('web',file)))
    }
    await page.close()
    console.log('Desktop and touch checks passed')
  } finally { await browser.close() }
})().catch(e=>{console.error(e);process.exitCode=1})
