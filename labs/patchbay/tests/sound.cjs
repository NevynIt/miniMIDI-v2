// Run from labs/patchbay with dist served on localhost. No physical I/O.
// Inspect only the last node feeding the silent sink, including after mute.
const { chromium } = require('playwright')
const assert = require('node:assert/strict')
const fs = require('node:fs')
const path = require('node:path')
const { execFileSync } = require('node:child_process')
const { pathToFileURL } = require('node:url')
const base = new URL(process.env.PATCHBAY_URL || 'http://127.0.0.1:8109/')
const pages = ['', 'Patchbay.html', 'artifacts/Night-Ferry.html', 'r75/', 'r77/', 'r87/', 'r117/', 'r100/', 'r130/']
const html = file => file === '' || file.endsWith('/') ? file + 'index.html' : file
const root = path.resolve('build/sound-review')
const gallery = path.join(root, 'gallery')
const labs = new URL('/minimidi', base).href

function silentSink() {
  const forbid = () => { throw Error('Unexpected media or device access') }
  HTMLMediaElement.prototype.play = forbid
  navigator.requestMIDIAccess = forbid
  if (navigator.mediaDevices) navigator.mediaDevices.getUserMedia = forbid
  window.AudioContext = class extends window.AudioContext {
    constructor(options) {
      super({ ...options, sinkId: { type: 'none' } })
      if (this.sinkId?.type !== 'none') throw Error('A silent output is required')
      window.contexts++
    }
  }
  window.contexts = 0
  window.outputs = []
  const connect = AudioNode.prototype.connect
  AudioNode.prototype.connect = function (target, ...args) {
    if (target === this.context.destination) {
      const meter = this.context.createAnalyser()
      connect.call(this, meter)
      const block = new Float32Array(meter.fftSize)
      window.outputs.push(this)
      window.peak = () => {
        meter.getFloatTimeDomainData(block)
        return Math.max(...block.map(Math.abs))
      }
    }
    return connect.call(this, target, ...args)
  }
}
async function ready(page) {
  if (await page.locator('#engine #status').count())
    await page.waitForFunction(() => document.getElementById('status').textContent === 'WASM ready')
  await page.evaluate(() => document.fonts.ready)
}
const signal = page => page.waitForFunction(() => window.peak?.() > .0005)
async function quiet(page, wait = 100) {
  await page.waitForTimeout(wait)
  assert.equal(await page.evaluate(() => window.peak?.() || 0), 0)
}
async function label(page, enabled) {
  const target = page.getByRole('button', { name: enabled ? 'Mute sound' : 'Enable sound', exact: true })
  assert.equal(await target.count(), 1)
  assert.equal(await target.getAttribute('aria-pressed'), String(enabled))
}
async function exercise(page, file) {
  const toggle = page.locator('header [data-sound]')
  const play = file === 'r75/' ? '#pc1' : file === 'r77/' ? '#a' :
    file === 'r87/' ? '#keysA .key:first-child' : '#play'
  const ferry = file.includes('Ferry')
  const editor = file === '' || file === 'Patchbay.html'
  const saved = () => page.evaluate(() => localStorage.getItem('mini-patch-1'))
  await ready(page)
  await label(page, false)
  assert.equal(await page.evaluate(() => window.contexts), 0)
  if (editor) {
    await page.fill('#bpm','137')
    await page.locator('#bpm').press('Tab')
    await page.reload()
    await ready(page)
    assert.equal(await page.inputValue('#bpm'), '137')
    await page.click('#batch')
    await page.click('.pad[data-a="0"][data-b="8"]')
  }
  const patch = editor && await saved()
  const enableFirst = ferry && page.url().startsWith('file:')
  if (!enableFirst) await page.click(play)
  if (ferry && !enableFirst) await page.waitForSelector('#play:text-is("Stop")')
  await quiet(page)
  assert.equal(await page.evaluate(() => window.outputs.every(g => g.gain.value === 0)), true)
  await toggle.press('Enter')
  await label(page, true)
  if (enableFirst) {
    await page.waitForSelector('#play:enabled')
    await quiet(page)
    await page.click(play)
  }
  await signal(page)
  const peak = await page.evaluate(() => window.peak())
  await toggle.press('Space')
  await label(page, false)
  assert.equal(await page.evaluate(() => window.outputs[0].gain.value), 0)
  await quiet(page)
  await toggle.click()
  await signal(page)
  // Revoke permission in the same task as the async resume request.
  await toggle.evaluate(b => { b.click(); b.click(); b.click() })
  await label(page, false)
  await quiet(page)
  assert.deepEqual(await page.evaluate(() => [window.contexts,window.outputs.length,window.outputs[0].gain.value]),[1,1,0])
  if (editor) {
    assert.equal(await saved(), patch)
    assert(await page.locator('#apply').isVisible())
    assert.equal(await page.locator('.pad[data-a="0"][data-b="8"]').getAttribute('aria-pressed'), 'false')
  }
  console.log('PASS', file || '/', 'pre-opt-in silence, sound, mute, resume, rapid toggle. Peak', peak.toFixed(5))
}
async function firstKeys(page) {
  const key = '#keysA .key:first-child'
  const listen = value => page.selectOption('#target',value)
  const preset = value => page.selectOption('#preset',value)
  await page.click('[data-sound]')
  await signal(page)
  await page.click('#mute')
  await quiet(page)
  await listen('stage')
  await signal(page)
  await page.click('#mute')
  await signal(page)
  await page.click('#stage')
  await page.click(key)
  await signal(page)
  await page.click('#stage')
  await quiet(page,350)
  await preset('1')
  await page.click(key)
  await quiet(page)
  await listen('stage')
  await signal(page)
  await listen('local')
  await page.click('#keysB .key:first-child')
  await signal(page)
  await preset('2')
  await page.click(key)
  await signal(page)
  await preset('3')
  await page.click(key)
  await quiet(page)
  await listen('stage')
  await quiet(page)
  await preset('4')
  await page.click(key)
  await quiet(page)
  await listen('stage')
  await signal(page)
  await preset('5')
  await page.click(key)
  await signal(page)
  await page.click('#demo')
  await signal(page)
  await page.waitForFunction(() => document.getElementById('compareTitle').textContent.includes('5,632'),null,{timeout:6500})
  await quiet(page,350)
  await listen('lost')
  await signal(page)
  await page.waitForFunction(() => document.getElementById('compareTitle').textContent.includes('32,736'))
  await signal(page)
  await listen('stage')
  await quiet(page)
  await listen('lost')
  await signal(page)
  await page.click('#panic')
  await quiet(page)
  console.log('PASS First Keys local mute, split, powered receiver, external, empty, lost and recovered C4, Panic')
}
async function examples(page, file) {
  await page.reload()
  await ready(page)
  await page.click('[data-sound]')
  await quiet(page)
  if (file==='r130/') {
    const select = async selector=>{
      await page.click(selector)
      await page.waitForSelector('#play:enabled')
      await page.waitForSelector('#play:text-is("Ⅱ Pause")')
    }
    await page.click('#play')
    await signal(page)
    await select('[data-take="0"]')
    await quiet(page,220)
    await select('[data-out="2"]')
    await signal(page)
    await select('[data-take="2"]')
    await signal(page)
    await select('[data-take="3"]')
    await signal(page)
    await select('[data-out="0"]')
    await signal(page)
    await select('#halo')
    await signal(page)
    await select('[data-out="1"]')
    await signal(page)
    await select('[data-out="2"]')
    await signal(page)
    await select('[data-out="3"]')
    await quiet(page,160)
    await select('[data-shift="1"]')
    await signal(page)
    await page.keyboard.press('Escape')
    await quiet(page)
    await page.click('#play')
    await signal(page)
    await page.click('#panic')
    await quiet(page)
    console.log('PASS Reflections, dry, null, room, octave, loss, Main, stereo, fold, side, skew and Panic')
  } else if (file==='r100/') {
    await page.click('#play')
    await signal(page)
    for (let choice = 1; choice < 6; ++choice) {
      await page.click('[data-take="'+choice+'"]')
      await page.waitForTimeout(140)
      await signal(page)
    }
    await page.waitForSelector('#record:visible')
    await quiet(page)
    await page.click('#record')
    await quiet(page)
    await page.click('#play')
    await signal(page)
    await page.keyboard.press('Escape')
    await quiet(page)
    console.log('PASS Still playing, six scores, automatic Panic, Record refused, fresh Play and Esc')
  } else if (file==='r117/') {
    await page.click('[data-parts="14"]')
    await signal(page)
    await page.waitForSelector('#revision:text-is("Rev 2")')
    for (const value of ['0','1','2','3','4','5']) {
      await page.selectOption('#monitor',value)
      await page.waitForTimeout(125)
      await signal(page)
    }
    await page.click('#panic')
    await quiet(page)
    console.log('PASS Quartet dry, octave, room, answer, Main, Print and Panic')
  } else if (file.includes('Ferry')) {
    await page.click('#play')
    for (const scene of await page.locator('#scenes button').all()) {
      await scene.click()
      await page.waitForTimeout(150)
      await signal(page)
    }
    console.log('PASS all four Night Ferry scenes')
  } else {
    const options = await page.locator('#scene option').evaluateAll(all => all.map(el => el.value))
    for (const value of options) {
      await page.selectOption('#scene',value)
      if (!file && value==='3') { // Stereo check generates alternating clicks.
        await signal(page)
        continue
      }
      await quiet(page)
      if (!file && value==='6') {
        await page.click('#play')
        await quiet(page)
        await page.click('#midi')
        await page.click('.pad[data-a="1"][data-b="8"]')
        await page.click('#audio')
        await page.click('.pad[data-a="14"][data-b="24"]')
        await signal(page)
      } else if (!file && value==='4') {
        await page.click('#probe')
        await signal(page)
      } else {
        for(const button of file==='r77/' ? ['#a','#b'] : ['#play']) {
          await page.click(button)
          await signal(page)
          await page.click(button)
          if(file) await quiet(page)
        }
      }
    }
    console.log('PASS',file||'editor',options.length,'selectable scores or patches')
  }
  await page.click('[data-sound]')
  await quiet(page)
}
async function layout(page, i) {
  for (const width of [320,350,375,390,430,480,520,570,640,720,768,980,996,1024,1171,1366]) {
    await page.setViewportSize({width,height:820})
    const bad = await page.evaluate(() => {
      const header = document.querySelector('header')
      const nodes = [...header.querySelectorAll('button,a[aria-label="miniMIDI Labs"]')].map(e=>e.getBoundingClientRect())
      const clipped = nodes.some(n=>!n.width || n.left<0 || n.right>innerWidth+1)
      const overlap = nodes.some((n,i)=>nodes.slice(i+1).some(m=>m.right>n.left && m.left<n.right && m.bottom>n.top && m.top<n.bottom))
      return clipped || overlap || document.documentElement.scrollWidth>innerWidth || header.scrollWidth>innerWidth
    })
    if (bad || width===320 || width===1366)
      await page.screenshot({path:path.join(root,'page-'+i+'-'+width+'.png')})
    assert(!bad, 'Header or document overflow ' + width + ' ' + page.url())
  }
}
async function nav(page, url, target, method) {
  await page.goto(url)
  await ready(page)
  const logo = page.getByRole('link',{name:'miniMIDI Labs',exact:true})
  assert.equal(await logo.count(),1)
  assert.equal(await logo.locator('span').textContent(),'miniMIDI')
  assert(await logo.locator('svg').isVisible())
  assert.equal(await logo.evaluate(a=>a.href),target)
  if (method==='Enter') {
    await page.keyboard.press('Tab')
    assert(await logo.evaluate(a=>a===document.activeElement))
    await page.keyboard.press('Enter')
  } else await logo.locator(method).click()
  await page.waitForURL(target)
}
async function preferences(browser) {
  const ctx=await browser.newContext()
  await ctx.addInitScript(silentSink)
  const errors=[]
  ctx.on('page',p=>{
    p.setDefaultTimeout(4500)
    p.on('pageerror',e=>errors.push(e.message))
  })
  const editor=await ctx.newPage(), demo=await ctx.newPage()
  const stored=p=>p.evaluate(()=>localStorage.getItem('minimidi.sound'))
  const toggle=p=>p.click('header [data-sound]')
  async function synced(p,on) {
    await p.waitForSelector('header [data-sound][aria-pressed="'+on+'"]')
    await label(p,on)
    assert.equal(await stored(p),on?'on':'off')
  }
  await editor.goto(base.href)
  await ready(editor)
  assert.equal(await stored(editor),null)
  await editor.fill('#bpm','137')
  await editor.locator('#bpm').press('Tab')
  await editor.click('#batch')
  await editor.click('.pad[data-a="0"][data-b="8"]')
  const patch=()=>editor.evaluate(()=>localStorage.getItem('mini-patch-1'))
  const before=await patch()
  await toggle(editor)
  for (const file of pages) {
    await demo.goto(new URL(file,base).href)
    await ready(demo)
    await synced(demo,true)
    assert.equal(await demo.evaluate(()=>window.contexts),0)
    if(file.includes('Ferry')) await demo.keyboard.down('a')
    else if(file==='r77/') await demo.keyboard.press('a')
    else await demo.click(file==='r75/'?'#pc1':file==='r87/'?'#keysA .key:first-child':'#play')
    await signal(demo)
    await toggle(editor)
    await synced(demo,false)
    assert.equal(await demo.evaluate(()=>window.outputs[0].gain.value),0)
    if(file.includes('Ferry')) await demo.keyboard.up('a')
    await quiet(demo)
    await toggle(editor)
    await synced(demo,true)
    await quiet(demo) // Another tab cannot start playback here.
    await toggle(demo)
    await synced(editor,false)
    await demo.reload()
    await ready(demo)
    await synced(demo,false)
    await toggle(demo)
    await synced(editor,true)
    await quiet(editor)
    console.log('PASS saved on/off, first gesture and cross-tab mute in both directions',file||'/')
  }
  assert.equal(await patch(),before)
  assert(await editor.locator('#apply').isVisible())
  // Same-document writes have no storage event. A restored page must re-read.
  await demo.evaluate(()=>{
    localStorage.setItem('minimidi.sound','ON')
    window.dispatchEvent(new PageTransitionEvent('pageshow',{persisted:true}))
  })
  await label(demo,false)
  assert.equal(await stored(demo),'ON')
  await demo.evaluate(()=>{
    localStorage.setItem('minimidi.sound','on')
    window.dispatchEvent(new PageTransitionEvent('pageshow',{persisted:true}))
  })
  await synced(demo,true)
  await quiet(demo)
  await editor.evaluate(()=>localStorage.removeItem('minimidi.sound'))
  await demo.waitForSelector('[data-sound][aria-pressed=false]')
  await label(demo,false)
  await demo.addInitScript(()=>{
    Object.defineProperty(window,'localStorage',{get(){throw new DOMException('Denied','SecurityError')}})
  })
  for (const [file, play] of [['r87/', '#keysA .key:first-child'], ['r117/', '#play'], ['r100/', '#play'], ['r130/', '#play']]) {
    await demo.goto(new URL(file,base).href)
    await ready(demo)
    await label(demo,false)
    await toggle(demo)
    await demo.click(play)
    await signal(demo)
    await toggle(demo)
    await quiet(demo)
    await label(demo,false)
  }
  assert.deepEqual(errors,[])
  await ctx.close()
  console.log('PASS pageshow, invalid and missing preferences, blocked storage and draft preservation')
}
async function run() {
  fs.mkdirSync(gallery,{recursive:true})
  fs.cpSync('dist',path.join(gallery,'patchbay'),{recursive:true})
  execFileSync('python3',['-B','../../docs/showcase/navigation.py',gallery])
  const browser=await chromium.launch({args:['--mute-audio','--disable-background-networking']})
  try {
    await preferences(browser)
    for (const [i,file] of pages.entries()) {
      const page=await browser.newPage()
      page.setDefaultTimeout(4500)
      const errors=[]
      page.on('pageerror',e=>{errors.push(e.message);console.error(e.message)})
      await page.addInitScript(silentSink)
      // The local server mounts the lab only. Stand in for both menu endpoints.
      const home = new URL('/gallery/',base).href
      await page.route('**/*',route=>{
        const url=route.request().url()
        if(url===labs || url===home) return route.fulfill({body:'miniMIDI Labs',contentType:'text/html'})
        if(url.startsWith(home)) return route.fulfill({path:path.join(gallery,html(url.slice(home.length)))})
        if(url.startsWith(base.href) || /^(data|file|blob):/.test(url)) return route.continue()
        return route.abort()
      })
      const url=new URL(file,base).href
      await page.goto(url)
      await ready(page)
      await layout(page,i)
      await exercise(page,file)
      if (file==='r87/') await firstKeys(page)
      else if (file!=='Patchbay.html') await examples(page,file)
      for (const how of ['svg','span','Enter']) {
        await nav(page,url,labs,how)
        await nav(page,home+'patchbay/'+file,home,how)
      }
      console.log('PASS hosted and gallery menu by symbol, wordmark and Tab/Enter',file||'/')
      if (file) {
        await page.context().setOffline(true)
        await page.goto(pathToFileURL('dist/'+html(file)).href)
        await exercise(page,file)
      }
      assert.deepEqual(errors,[])
      await page.close()
    }
  } finally { await browser.close() }
}
run().catch(e=>{console.error(e);process.exitCode=1})
