// End-to-end on a served lab or gallery. The browser has no audible sink.
// Run with node tests/sound.cjs http://localhost:8101/   (or .../dsp-vm/ ../)
const {chromium} = require('playwright')
const assert = require('node:assert/strict')
const fs = require('node:fs')
const path = require('node:path')
const previewServer = require('./preview-server.cjs')
let root = new URL(process.argv[2] || 'http://localhost:8101/')
let home
const pages = fs.readdirSync(path.join(__dirname,'../dist')).filter(s=>s.endsWith('.html')).sort()
const play = {
  index:'#audition', studio:'#audition', starter:'#play', night:'#play', reed:'#play', pulse:'#play', atlas:'#play', octave:'#play', guide:'#hearStep',
  tide:'#preview', sampler:'#phrase', native:'#listen', 'live-edits':'#listen', undertow:'#listen',
}

async function setup(browser,width) {
  const page = await browser.newPage({viewport:{width,height:860}})
  page.setDefaultTimeout(7500)
  page.errors = []
  page.on('pageerror', e => page.errors.push(e.message))
  page.on('response', r => {if (r.status()>=400) page.errors.push(r.url())})
  await page.route('**/*', route => {
    const url = route.request().url()
    if (url===home.href) return route.fulfill({contentType:'text/html',body:'<title>Experiment menu</title>'})
    if (url.startsWith(root.href) || /^(blob|data):/.test(url)) return route.continue()
    return route.abort()
  })
  await page.addInitScript(()=>{
    for (const key of ['requestMIDIAccess','mediaDevices','usb','serial'])
      Object.defineProperty(navigator,key,{value:undefined})
    // Observe the real mute state, independently of Chromium's process mute.
    window.players = []
    window.buses = []
    const play = HTMLMediaElement.prototype.play
    HTMLMediaElement.prototype.play = function(...args) {
      players.push(this)
      return play.apply(this,args)
    }
    const connect = AudioNode.prototype.connect
    AudioNode.prototype.connect = function(target,...args) {
      if (target === this.context.destination) {
        buses.push(this)
        // Keep the worklet graph live, with another zero-gain node at the sink.
        const silent = this.context.createGain()
        silent.gain.value = 0
        connect.call(silent,target)
        target = silent
      }
      return connect.call(this,target,...args)
    }
  })
  return page
}

async function ready(page,name,query='') {
  await page.goto(new URL(name+'.html'+query,root).href)
  if (['studio','night','reed','pulse','atlas','octave','index'].includes(name)) await page.waitForSelector('main:not([inert])')
  if (name==='sampler') await page.waitForSelector('#bells:enabled')
  if (name==='undertow') await page.waitForFunction(()=>document.querySelector('#state').textContent==='Preview')
  assert.deepEqual(page.errors,[],name)
}

async function render(page,selector) {
  const previous = await page.evaluate(()=>players.length)
  await page.click(selector)
  await page.waitForFunction(n=>players.length>n || buses.length,previous)
  const result = await page.evaluate(async () => {
    if (!players.length) return {gain:buses.map(b=>b.gain?.value)}
    const p = players.at(-1)
    const raw = await (await fetch(p.src)).arrayBuffer()
    const samples = new Int16Array(raw,44)
    let hash=2166136261,peak=0
    for (const x of samples) {
      peak=Math.max(peak,Math.abs(x))
      hash=Math.imul(hash^(x&65535),16777619)>>>0
    }
    return {hash:hash.toString(16),peak,muted:p.muted}
  })
  if (result.gain) assert.ok(result.gain.every(x=>x===1),JSON.stringify(result))
  else {
    assert.ok(result.peak>0,selector+' silent on '+page.url())
    assert.equal(result.muted,false)
  }
  return result.hash
}

async function checkPages(browser,width) {
  const page = await setup(browser,width)
  // One pass enters every demo with sound already enabled, the other muted.
  const remembered = width===375
  await ready(page,'demos')
  assert.equal(await page.evaluate(()=>localStorage.getItem('minimidi.sound')),null)
  if (remembered) await page.click('#soundToggle')
  for (const file of pages) {
    const name=file.slice(0,-5)
    console.log(width,name)
    await ready(page,name)
    const button = page.locator('header #soundToggle')
    const logo = page.locator('a').first()
    assert.equal(await logo.evaluate(a=>a.href),home.href)
    assert.equal(await page.locator('a').evaluateAll((as,home)=>as.filter(a=>a.href===home).length,home.href),1)
    assert.equal((await logo.innerText()).trim(),'miniMIDI')
    assert.ok(await logo.locator('svg').isVisible())
    assert.ok(await page.evaluate(()=>{
      const box = document.querySelector('header').getBoundingClientRect()
      return [...document.querySelectorAll('header a,header button,header .tiny')].every(el=>
        el.getBoundingClientRect().bottom<=box.bottom+1)
    }),'header bounds on '+name)
    assert.equal(await button.getAttribute('aria-pressed'),String(remembered))
    assert.equal(await page.getByRole('button',{name:remembered?'Mute sound':'Enable sound',exact:true}).count(),1)
    assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
    if (!remembered) await button.press('Space')
    assert.equal(await button.getAttribute('aria-pressed'),'true')
    assert.equal(await page.getByRole('button',{name:'Mute sound',exact:true}).count(),1)
    assert.deepEqual(await page.evaluate(()=>[players.length,buses.length]),[0,0],'Unexpected playback on enable')
    if (width===375) {
      const hash=await render(page,play[name]||'#hearExample')
      if (name==='capacity') assert.equal(hash,'59bf1216')
      if (name==='voices') assert.equal(hash,'96b9018b')
      if (!hash) await page.waitForTimeout(100)
      // No timer, animation frame or audio-end callback is allowed to be needed.
      assert.ok(await button.evaluate(b=>{
        b.click()
        return !labSound.enabled && buses.every(g=>g.gain.value===0) && players.every(p=>p.muted)
      }),'mute on '+name)
    } else await button.click()
    assert.equal(await button.getAttribute('aria-pressed'),'false')
    assert.equal((await button.innerText()).trim(),'Enable sound')
    assert.equal(await page.evaluate(()=>localStorage.getItem('minimidi.sound')),'off')
    if (remembered) await button.press('Space')
    assert.deepEqual(page.errors,[],name)
    if (width===375) await logo.press('Enter')
    else await logo.locator('svg').click()
    await page.waitForURL(home.href)
  }
  await page.close()
}

async function sharedPreference(browser) {
  const context = await browser.newContext({viewport:{width:1100,height:860}})
  const page = await setup(context,1100)
  const peer = await context.newPage()
  // An independent page at another lab path, with the same origin and no DSP code.
  const url = new URL('../other-lab/',root)
  await peer.route(url.href,r=>r.fulfill({contentType:'text/html',body:'<title>Other lab</title>'}))
  await peer.goto(url.href)
  const read = () => peer.evaluate(()=>localStorage.getItem('minimidi.sound'))
  const write = value => peer.evaluate(v=>localStorage.setItem('minimidi.sound',v),value)
  const check = async on => {
    await page.waitForFunction(on=>labSound.enabled===on,on)
    assert.equal(await page.getAttribute('#soundToggle','aria-pressed'),String(on))
    assert.equal(await page.innerText('#soundToggle'),on?'Mute sound':'Enable sound')
  }
  await write('ON')
  await ready(page,'index')
  await check(false)
  assert.equal(await read(),'ON','invalid values must not be rewritten on load')
  await page.click('#soundToggle')
  assert.equal(await read(),'on')
  await page.reload()
  await page.waitForSelector('main:not([inert])')
  await check(true)
  assert.deepEqual(await page.evaluate(()=>[players.length,buses.length]),[0,0])
  await render(page,'#play')
  await write('off')
  await check(false)
  assert.ok(await page.evaluate(()=>buses.length && buses.every(b=>b.gain.value===0)))
  await write('on')
  await check(true)
  assert.ok(await page.evaluate(()=>buses.every(b=>b.gain.value===0)),'remote opt-in started sound')
  await page.click('#sourceTab')
  assert.ok(await page.evaluate(()=>buses.every(b=>b.gain.value===1)),'first local interaction')
  await page.click('#stop')
  await ready(page,'demos')
  await render(page,'#hearExample')
  await peer.evaluate(()=>localStorage.removeItem('minimidi.sound'))
  await check(false)
  assert.ok(await page.evaluate(()=>players.at(-1).muted))
  assert.equal(await read(),null)
  await write('on')
  await check(true)
  await page.click('#soundToggle')
  assert.equal(await read(),'off')
  await page.evaluate(()=>{
    // Same-document writes don't send storage events. Test pageshow separately.
    window.dispatchEvent(new PageTransitionEvent('pagehide',{persisted:true}))
    localStorage.setItem('minimidi.sound','on')
    window.dispatchEvent(new PageTransitionEvent('pageshow',{persisted:true}))
  })
  await check(true)
  await page.evaluate(()=>window.dispatchEvent(new PageTransitionEvent('pagehide',{persisted:true})))
  assert.equal(await read(),'on')
  await write('off')
  await page.evaluate(()=>window.dispatchEvent(new PageTransitionEvent('pageshow',{persisted:true})))
  await check(false)
  assert.equal(await page.evaluate(()=>players.length),1,'restoring sound must not play another clip')
  await page.addInitScript(()=>{
    Object.defineProperty(window,'localStorage',{get(){throw new DOMException('Blocked','SecurityError')}})
  })
  await ready(page,'demos')
  await check(false)
  await page.click('#soundToggle')
  await render(page,'#hearExample')
  await page.click('#soundToggle')
  await check(false)
  assert.ok(await page.evaluate(()=>players.at(-1).muted))
  assert.deepEqual(page.errors,[])
  await context.close()
  console.log('Shared preference, tab sync, pageshow, no autoplay and blocked storage passed')
}

async function examples(browser) {
  const page = await setup(browser,1100)
  for(const [name,id] of [['index','patch'],['studio','example']]) {
    await ready(page,name)
    const variants=await page.locator('#'+id+' option:not([hidden])').evaluateAll(os=>os.map(o=>o.value))
    for (const patch of variants) {
      await ready(page,name,'?patch='+patch)
      assert.equal(await page.inputValue('#'+id),patch)
      const editor=page.locator('#sourceText')
      if (name==='index') await editor.fill((await editor.inputValue())+'\n; unsaved')
      await page.click('#soundToggle')
      await render(page,'#audition')
      await page.click('#soundToggle')
      if (name==='index') {
        assert.match(await editor.inputValue(),/; unsaved$/)
        if (patch==='runaway') assert.match(await editor.inputValue(),/  jmp loop/)
      }
    }
    console.log(variants.length,name,'previews passed')
  }
  await ready(page,'guide')
  await page.click('#soundToggle')
  const ids = await page.locator('.index a[href^="#op-"]').evaluateAll(as=>[...new Set(as.map(a=>a.hash))])
  assert.equal(ids.length,64)
  for (const hash of ids) {
    await page.evaluate(h=>location.hash=h,hash)
    await page.waitForFunction(h=>document.querySelector('#mnemonic').innerText.toLowerCase()===h.slice(4),hash)
    const before = await page.innerText('#watch')
    await render(page,'#hearStep')
    assert.equal(await page.innerText('#watch'),before)
    await page.click('#step')
    assert.ok(!(await page.innerText('#watch')).includes('?'))
  }
  console.log(ids.length,'opcode lessons passed')
  await ready(page,'streaming')
  const hashes = new Set()
  for (const choice of await page.locator('.keys button').all()) {
    await choice.click()
    hashes.add(await render(page,'#hearExample'))
  }
  assert.equal(hashes.size,9)
  console.log(hashes.size,'distinct streaming trials passed')
  await ready(page,'sweep')
  const original=await render(page,'#hearExample')
  await page.click('#hearExample')
  assert.equal(await page.evaluate(()=>players.at(-1).paused),true)
  await page.click('button[data-run="lossB"]')
  assert.notEqual(await render(page,'#hearExample'),original)
  for (const index of [1,2,3]) {
    await page.selectOption('#soundPreview select',{index})
    assert.notEqual(await render(page,'#hearExample'),original)
  }
  await page.click('#soundToggle')
  await ready(page,'index')
  await page.click('#play')
  await page.waitForFunction(()=>buses.length)
  assert.ok(await page.evaluate(()=>buses.every(b=>b.gain.value===0)))
  await page.click('#soundToggle')
  assert.ok(await page.evaluate(()=>buses.every(b=>b.gain.value===1)))
  await page.click('#soundToggle')
  assert.ok(await page.evaluate(()=>buses.every(b=>b.gain.value===0)))
  await page.click('#stop')
  assert.deepEqual(page.errors,[])
  await page.close()
}
;(async()=>{
  const browser=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-background-networking']})
  const local = root.protocol==='http:' && !['127.0.0.1','localhost'].includes(root.hostname)
    ? await previewServer(root) : null
  if (local) root=local.url
  home = new URL(process.argv[3] || '/minimidi',root)
  try {
    await sharedPreference(browser)
    await checkPages(browser,375)
    await checkPages(browser,1280)
    await examples(browser)
    console.log(pages.length+' pages passed · opt-in, synchronous mute, keyboard and logo navigation')
  } finally { await browser.close(); local?.close() }
})().catch(e=>{console.error(e);process.exitCode=1})
