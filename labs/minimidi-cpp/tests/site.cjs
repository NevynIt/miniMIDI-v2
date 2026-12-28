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
    return route.fulfill({path:path.resolve('web',url.slice(base.length) || 'index.html')})
  })
  await page.goto(base)
  assert.equal(await page.locator('header a').first().getAttribute('href'),'/minimidi')
  assert.deepEqual(await page.evaluate(() => {
    const ids = [...document.querySelectorAll('[id]')].map(n=>n.id)
    return [...ids.filter((id,i)=>ids.indexOf(id)!==i),
      ...[...document.links].filter(a=>a.origin===location.origin && a.hash && !document.getElementById(decodeURIComponent(a.hash.slice(1)))).map(a=>a.hash)]
  }),[])
  assert.equal(await page.locator('section[id$=".hpp"] article').count(),759)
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
  assert.deepEqual(errors,[])
  await page.close()
}
;(async()=>{
  const browser = await chromium.launch({args:['--no-sandbox']})
  try {
    await test(browser,false)
    await test(browser,true)
    console.log('Desktop and touch checks passed')
  } finally { await browser.close() }
})().catch(e=>{console.error(e);process.exitCode=1})
