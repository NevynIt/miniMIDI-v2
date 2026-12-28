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
  // Preserve every published fence and the actual lesson text, including blank lines.
  const read = file => require('node:fs').readFileSync(file,'utf8')
  const md = read('documentation/guides/play.md')
  for (const [,id,source] of md.matchAll(/^## (.+)\n([\s\S]*?)(?=^## |(?![\s\S]))/gm)) {
    const key = page.locator('[id="'+id+'"]')
    const fences = [...source.matchAll(/^```(?:cpp|sh)\n([\s\S]*?)^```/gm)].map(m=>m[1])
    assert.deepEqual(await key.locator('pre.program').allTextContents(),fences,id)
  }
  const lesson = read('documentation/windows.cpp')
  assert.equal(await page.locator('#lesson').textContent(),lesson)
  // Deep links bypass the introduction. Keep safety advice with the copied program.
  assert.match(lesson.split('#include')[0], /-DNDEBUG[\s\S]*null pointer/)
  for (const id of ['lesson','step-Setup','step-Mix','step-Borrow','step-Replace']) {
    await page.goto(base+'#'+id)
    const target = page.locator('#'+id)
    await target.waitFor({state:'visible'})
    assert.match(await target.innerText(), /-DNDEBUG/)
    if (id === 'step-Mix') assert.match(await target.innerText(), /null pointer[\s\S]*assert\(block\)/)
  }
  await page.goto(base+'#start')
  const parts = lesson.split(/^    \/\/ (\w+)\n/m)
  for (let i=1;i<parts.length;i+=2) {
    assert.equal(await page.locator('#step-'+parts[i]+' .excerpt').textContent(),
      parts[i+1].replace(/}\n$/,'').trimEnd())
  }
  if (mobile) {
    await page.click('#browse')
    await page.click('nav a[href="#class-Track"]')
    await page.waitForSelector('#class-Track:visible')
    assert(await page.locator('nav').isHidden())
  }
  for (const name of ['Track','Pcm','Track::Ticket','Track::Transfer']) {
    await page.fill('input[type=search]','minimidi::'+name)
    const result = page.locator('#results a').first()
    assert.equal(decodeURIComponent(await result.getAttribute('href')),'#class-'+name)
    await result.click()
    const section = page.locator('[id="class-'+name+'"]')
    await section.waitFor({state:'visible'})
    const text = await section.innerText()
    assert(text.indexOf('#include') < text.indexOf('Generated C++ reference'))
    for (const member of await section.locator('.member').all()) {
      const id = decodeURIComponent((await member.locator('h3 a').getAttribute('href')).slice(1))
      const owner = page.locator('article[id="'+id+'"]')
      assert.deepEqual(await member.locator('[data-api]').allTextContents(),
        await owner.locator('[data-api]').allTextContents(),id)
      for (const field of await member.locator('[data-api]').all()) assert(await field.isVisible())
    }
  }
  // Check the passage reached below the introduction, independently of the example above it.
  const outcome = 'class-Track::Ticket-separate-the-recording-result-from-the-ticket-check'
  await page.goto(base+'#'+encodeURIComponent(outcome))
  const passage = await page.locator('[id="'+outcome+'"]').evaluate(heading => {
    const paragraphs = []
    for (let p = heading.nextElementSibling; p && p.matches('p'); p = p.nextElementSibling)
      paragraphs.push(p.innerText)
    return paragraphs.join(' ')
  })
  assert.match(passage, /idle.*nothing to wait for/)
  assert.match(passage, /second take is pending.*keep the slot reserved/)
  assert.match(passage, /complete\(second.ticket, false\).*returns true.*clears the whole block/)
  for (const [name, meaning] of [['slots','total capacity'],['future','blocks reserved ahead']]) {
    const qualified = 'minimidi::Track::'+name
    const entry = page.locator('article[data-qualified="'+qualified+'"]')
    const member = page.locator('#class-Track .member').filter({has:page.getByRole('link',{name:name+' · '+meaning,exact:true})})
    await page.goto(base+'#class-Track')
    const signature = await member.locator('pre').textContent()
    assert.equal(signature, await entry.locator('pre').textContent())
    assert.match(signature, /^static constexpr std::size_t slots = Slots/)
    assert.equal(signature.includes('future = Future'),name==='future')
    assert.match(await member.innerText(), /declaration/)
    await member.locator('h3 a').click()
    await entry.waitFor({state:'visible'})
    assert(await entry.evaluate(e=>e.matches(':target')))
    await entry.getByText('Track guide',{exact:true}).first().click()
    await page.fill('input[type=search]',qualified)
    const result = page.locator('#results a').first()
    assert.equal(await result.innerText(),qualified+' · '+meaning+' · Reference')
    await result.click()
    await entry.waitFor({state:'visible'})
    assert(await entry.evaluate(e=>e.matches(':target')))
    assert.match(await entry.innerText(), /declaration/)
  }
  for (const [step,type] of [['Borrow','Transfer'],['Replace','Ticket']]) {
    const name = 'class-Track::'+type
    await page.goto(base+'#step-'+step)
    await page.locator('#step-'+step+' a[href="#'+encodeURIComponent(name)+'"]').first().click()
    await page.locator('[id="'+name+'"] a[href="#step-'+step+'"]').first().click()
    await page.waitForSelector('#step-'+step+':target')
  }
  await page.fill('input[type=search]','Revision::publish')
  const labels = await page.locator('#results a').allTextContents()
  const overloads = labels.filter(x => x.startsWith('minimidi::storage::Revision::publish'))
  assert.equal(new Set(overloads).size,2)
  assert.equal(overloads.filter(x=>x.includes('delete')).length,1)
  // Check visible articles by stable destination, including both publish overloads.
  const article = name => page.locator('section[id$=".hpp"] article[data-qualified="'+name+'"]')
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
  const term = page.locator('#start a[href="#audio-block"]')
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
    const url = require('node:url').pathToFileURL(path.resolve('web/index.html')).href+'#downloads'
    const files = ['./miniMIDI.tar.gz','./demo/windows-demo.zip',
      ...fs.readdirSync('include/minimidi').filter(f=>f.endsWith('.hpp')).map(f=>'./include/minimidi/'+f)]
    for (const file of files) {
      // Isolate each gesture from Chromium's repeated-download throttling.
      const page = await browser.newPage()
      await page.goto(url)
      const [d] = await Promise.all([
        page.waitForEvent('download',{timeout:10000}),
        page.locator('#downloads a[download][href="'+file+'"]').click({timeout:5000})
      ])
      assert.equal(d.suggestedFilename(),path.basename(file))
      assert.deepEqual(fs.readFileSync(await d.path()),fs.readFileSync(path.resolve('web',file)))
      await page.close()
    }
    console.log('Desktop and touch checks passed')
  } finally { await browser.close() }
})().catch(e=>{console.error(e);process.exitCode=1})
