const {chromium} = require('playwright')
const assert = require('node:assert/strict')
const path = require('node:path')
const home = 'https://pilot.invalid/minimidi/cpp/'

async function inspect(browser, width) {
  const page = await browser.newPage({viewport:{width,height:760},hasTouch:width<600})
  page.setDefaultTimeout(4000)
  await page.route('**/*', route => {
    const url = route.request().url()
    if (!url.startsWith(home)) return route.abort()
    const file = url.slice(home.length) + (url.endsWith('/') ? 'index.html' : '')
    return route.fulfill({path:path.resolve('web',file)})
  })
  const errors = []
  page.on('pageerror', e => errors.push(e.message))
  for (const id of ['step-Borrow','class-Track']) {
    await page.goto(home+'#'+id)
    const link = page.locator('#'+id+' a[href="#history"]')
    if (width<600) await link.tap()
    else await link.press('Enter')
    await page.waitForSelector('#history:target')
    assert(await page.locator('#history').evaluate(e => document.activeElement===e))
  }
  await page.reload()
  const map = page.locator('#history')
  await map.waitFor()
  assert.equal(await map.locator('th[scope=col]').count(),3)
  assert.equal(await map.locator('th[scope=row]').count(),8)
  const rows = await map.locator('tbody tr').evaluateAll(all =>
    all.map(r => [...r.cells].map(c => c.textContent)))
  assert.deepEqual(rows[0],['0','Block 0 (−5)','Block 8 (+2)'])
  assert.deepEqual(rows[6],['6','Block 6 (+1)','Block 6 (now)'])
  for (let i=1;i<8;i++) {
    assert.equal(rows[i][0],String(i))
    for (const col of rows[i].slice(1)) assert(col.startsWith('Block '+i+' '))
  }
  assert((await map.innerText()).includes('returns false'))
  assert(await map.evaluate(e => e.scrollWidth<=e.clientWidth && document.documentElement.scrollWidth<=innerWidth))
  const demo = page.locator('#architecture a[href="./demo/#history"]')
  await demo.press('Enter')
  await page.waitForSelector('#history:target #advance:enabled')
  assert.equal(page.url(),home+"demo/#history")
  const samples = page.locator('#cells b')
  const initial = await samples.allTextContents()
  assert.equal(initial[7],'12000')
  await page.locator('#advance').press('Enter')
  await page.keyboard.press('Space')
  assert.equal(await page.locator('#cells .present b').innerText(),'12000')
  await page.locator('#clear').press('Enter')
  assert.deepEqual(await samples.allTextContents(),initial)
  assert.deepEqual(errors,[])
  await page.close()
  console.log(width,'slot comparison, links, silent inspector and restart passed')
}

;(async()=>{
  const browser = await chromium.launch()
  try {
    for (const width of [320,375,1280]) await inspect(browser,width)
  } finally { await browser.close() }
})().catch(err=>{console.error(err);process.exitCode=1})
