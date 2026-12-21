const { chromium } = require('playwright')
const assert = require('node:assert/strict')
const http = require('node:http')
const fs = require('node:fs')
const { once } = require('node:events')
const prefix = '/minimidi/virtual-rig/'
const errors = []
const results = {}
fs.mkdirSync('build',{recursive:true})
// The original three-tab demo once occupied the same URL as the full rig.
// Use real HTTP caching here. Playwright request interception disables it.
let original = false
const proxy = http.createServer(async (req,res) => {
  if (req.url === '/minimidi') return res.end('Labs index fixture')
  if (!req.url.startsWith(prefix)) return res.writeHead(404).end()
  const path = req.url.slice(prefix.length)
  const root = original ? 'three/' : ''
  const upstream = await fetch('http://127.0.0.1:' + (process.env.RIG_TEST_PORT || 8106) + '/' + root + path)
  const headers = {'Content-Type':upstream.headers.get('content-type')}
  if (root && path.endsWith('.js')) headers['Cache-Control'] = 'public, max-age=86400'
  res.writeHead(upstream.status,headers)
  res.end(Buffer.from(await upstream.arrayBuffer()))
})

function observe() {
  // Read actual deliveries without adding a test interface to the application.
  window.AudioContext = class extends AudioContext {
    constructor(options) {
      super({...options,sinkId:{type:'none'}})
      window.monitor = this
    }
  }
  window.traces = []
  window.frames = []
  window.SharedWorker = class extends SharedWorker {
    constructor(...args) {
      super(...args)
      this.port.addEventListener('message',({data:m})=>{
        if (m.type==='state') window.patch = m.rig
        if (m.type==='trace') traces.push(m)
        if (m.type==='levels') frames.push(Array.from(m.peaks))
      })
    }
  }
}
async function open(page) {
  await page.waitForFunction(()=>window.patch && !document.querySelector('#listen').disabled)
  return page
}
async function launch(p,selector) {
  const [child] = await Promise.all([p.context().waitForEvent('page'),p.locator(selector).click()])
  return open(child)
}
async function click(p,selector) {
  await p.locator(selector).click()
}
async function wait(p,fn) {
  try { await p.waitForFunction(fn) } catch (error) {
    console.error(String(fn),await p.evaluate(()=>[frames.slice(-1),traces.slice(-1),patch.strips[3],patch.playing,patch.recording]))
    throw error
  }
}
async function layout(p,name) {
  await p.screenshot({path:'build/rig-'+name+'.png',fullPage:true})
  const widths = []
  for (const width of [350,390,768,1024,1366]) {
    await p.setViewportSize({width,height:860})
    await p.evaluate(()=>new Promise(r=>requestAnimationFrame(()=>requestAnimationFrame(r))))
    const w = await p.evaluate(()=>document.documentElement.scrollWidth)
    widths.push(w)
    assert(w <= width, name+' viewport '+width+' content '+w)
    if (width===390) await p.screenshot({path:'build/rig-'+name+'-phone.png',fullPage:true})
  }
  results[name+'Widths'] = widths
}
async function upgrade(browser,url) {
  const c = await browser.newContext()
  c.setDefaultTimeout(4000)
  await c.addInitScript(observe)
  const page = await c.newPage()
  const failures = []
  page.on('pageerror',e=>failures.push(e.message))
  try {
    original = true
    await page.goto(url)
    await page.waitForFunction(()=>document.querySelectorAll('#keys button').length===8)
    original = false
    await page.goto(url+'apc.html')
    await open(page)
    const device = page.locator('#apc')
    const lit = await device.evaluate(el=>Array.from({length:40},(_,i)=>el.led(i)).filter(Boolean).length)
    assert.equal(lit,32,'Expected 32 lit pads after upgrade, got '+lit+' · '+failures.join(', '))
    await click(page,'#listen')
    await page.waitForFunction(()=>patch.owner)
    await page.keyboard.down('q')
    await page.waitForFunction(()=>frames.some(p=>p[0] && p[7] && p[8]))
    await page.keyboard.up('q')
    await click(page,'.pad[data-note="0"]')
    await page.waitForFunction(()=>frames.some(p=>p[2]))
    await click(page,'[data-mode="Mixer"]')
    await click(page,'.pad[data-note="16"]')
    await page.waitForFunction(()=>patch.strips[0].level===50)
    assert(await device.evaluate(el=>el.hasAttribute('data-bare') && !el.hasAttribute('labeled')))
    await page.selectOption('#pad-print','coords')
    assert.equal(await device.locator('.pad[data-note="0"]').getAttribute('data-print'),'A5')
    await page.check('#labels')
    assert(await device.evaluate(el=>el.hasAttribute('labeled')))
    assert.deepEqual(failures,[])
    console.log('Cached three-tab demo → APC lights, Q, drum pad, stereo output and mixer control passed')
  } finally {
    original = false
    await c.close()
  }
}

async function run(browser,url) {
  const c = await browser.newContext({viewport:{width:1366,height:860}})
  c.setDefaultTimeout(6000)
  c.on('page',p=>{
    p.on('pageerror',e=>{errors.push(e.stack); console.error(p.url(),e.message)})
    p.on('console',m=>{ if (m.type()==='error') errors.push(m.text()) })
  })
  c.on('request',req=>{
    if (!['127.0.0.1',''].includes(new URL(req.url()).hostname)) errors.push(req.url())
  })
  await c.addInitScript(observe)
  const home = await c.newPage()
  await home.goto(url)
  await open(home)
  const workbench = name => launch(home,'.launchers a[href="'+name+'.html"]')
  const mixer = await workbench('mixer')
  await click(mixer,'#listen')
  await wait(home,()=>patch.owner)
  const apc = await workbench('apc')
  const patchbay = await workbench('patchbay')
  const seq = await workbench('sequencer')
  await wait(apc,()=>patch.score)
  await apc.locator('#apc').focus()
  await apc.keyboard.down('q')
  await wait(mixer,()=>frames.some(v=>v[0]>0 && v[7]>0))
  const synth = await launch(home,'[aria-label="Add Prism"]')
  await wait(synth,()=>location.search.startsWith('?id='))
  await wait(apc,()=>patch.players[3])
  assert(await apc.evaluate(()=>document.querySelector('#apc').led(0)?.color))
  await apc.keyboard.up('q')
  await wait(patchbay,()=>traces.some(t=>t.bytes[0]===128))
  assert.equal(await patchbay.locator('button[data-input][data-row="3"]').count(),10)
  assert.equal(await patchbay.locator('button[data-bus][data-row="3"]').count(),4)
  const firstId = await synth.evaluate(()=>patch.players[3].id)
  const copy = await launch(home,'[aria-label="Add Prism"]')
  await wait(copy,()=>patch.players[4] && document.querySelector('#program'))
  assert.notEqual(await copy.evaluate(()=>patch.players[4].id),firstId)
  await synth.reload()
  await open(synth)
  assert.equal(await synth.evaluate(()=>patch.players[3].id),firstId)
  assert.equal(await home.locator('a.preset').count(),0)
  await synth.locator('[data-cc="74"]').fill('112')
  await wait(copy,()=>patch.players[3].cc[74]===112 && patch.players[4].cc[74]!==112)
  await click(patchbay,'[data-input="0"][data-row="0"]')
  await click(patchbay,'[data-input="0"][data-row="4"]')
  await wait(apc,()=>patch.players[4].sources===0)
  await mixer.evaluate(()=>frames.length=0)
  await apc.locator('#apc').focus()
  await apc.keyboard.down('e')
  await wait(mixer,()=>frames.some(v=>v[3]>0 && v[0]===0 && v[4]===0 && v[7]>0))
  await click(patchbay,'[data-input="0"][data-row="3"]')
  await wait(mixer,()=>patch.players[3].sources===0 && frames.at(-1)?.[3]===0)
  await apc.keyboard.up('e')
  await click(apc,'[data-input="0"][data-row="0"]')
  await click(apc,'[data-input="0"][data-row="3"]')
  await click(patchbay,'[data-bus="2"][data-row="3"]')
  await wait(mixer,()=>document.querySelector('[data-bus="2"][data-row="3"]').getAttribute('aria-pressed')==='true')
  await mixer.locator('[data-row="5"][data-mix="fx"]').selectOption('3')
  await mixer.locator('[data-row="3"][data-mix="pan"]').fill('127')
  await wait(synth,()=>document.querySelector('[data-mix="pan"]').value==='127')
  await click(mixer,'[data-mix="solo"][data-row="3"]')
  await mixer.evaluate(()=>frames.length=0)
  await synth.keyboard.down('a')
  await wait(mixer,()=>frames.some(v=>v[3] && v[5] && v[8]>v[7]))
  await synth.keyboard.up('a')
  await click(mixer,'[data-mix="mute"][data-row="3"]')
  await wait(mixer,()=>patch.strips[3].mute && !frames.at(-1)?.some(Boolean))
  await click(mixer,'[data-mix="solo"][data-row="3"]')
  await click(mixer,'[data-mix="mute"][data-row="3"]')
  await click(mixer,'[data-bus="2"][data-row="3"]')
  await mixer.locator('[data-row="5"][data-mix="fx"]').selectOption('1')
  await mixer.locator('[data-row="3"][data-mix="pan"]').fill('74')
  await click(apc,'.knob[data-cc="48"]')
  await wait(mixer,()=>patch.strips[0].level===81)
  await click(apc,'.pad[data-note="0"]')
  await wait(patchbay,()=>traces.some(t=>t.input===1 && t.bytes[1]===36 && t.targets.includes(2)))
  console.log('APC keys, pads, LED retention, relative knob, duplicate instruments, cable cut, mute, solo, pan and send passed')

  // The actual two-port Strum processor needs both keys and a rhythm input.
  await copy.locator('#program').selectOption({label:'Strum'})
  await click(copy,'[data-input="0"]')
  await click(copy,'[data-input="1"]')
  await wait(mixer,()=>patch.players[4].sources===3)
  await mixer.evaluate(()=>frames.length=0)
  await apc.locator('#apc').focus()
  await apc.keyboard.down('q')
  await wait(mixer,()=>frames.length>=3)
  assert(await mixer.evaluate(()=>frames.every(v=>v[4]===0)))
  await apc.locator('.pad[data-note="0"]').hover()
  await apc.mouse.down()
  await wait(mixer,()=>frames.some(v=>v[4]>0))
  await apc.mouse.up()
  await apc.keyboard.up('q')
  console.log('APC keys plus pad triggered the two-input Strum player')

  // Remove a player using a different page. Its stale editor cannot affect the new occupant.
  home.once('dialog',d=>d.accept())
  await click(home,'[data-remove="4"]')
  await wait(copy,()=>!patch.players[4] && !location.search)
  await copy.close()
  await synth.locator('#program').selectOption('3')
  await wait(mixer,()=>patch.players[3].kind===3)
  await click(patchbay,'#diagram')
  await click(patchbay,'.wiremap >> nth=0 >> .from [data-port="8"]')
  await click(patchbay,'.wiremap >> nth=0 >> .to [data-port="3"]')
  const wires = patchbay.locator('.wiremap').last()
  await wires.locator('.from [data-port="5"]').dragTo(wires.locator('.to [data-port="3"]'))
  await wait(mixer,()=>patch.strips[5].routes===11)
  assert(await patchbay.evaluate(()=>Array.from(document.querySelectorAll('.wiremap')).every(box=>
    box.querySelector('svg').clientHeight===box.querySelector('.from').clientHeight)))
  await patchbay.screenshot({path:'build/rig-wiring.png',fullPage:true})
  await click(patchbay,'#diagram')
  await wait(synth,()=>patch.players[3].sources===257)
  await click(apc,'.scene[data-note="84"]')
  await wait(seq,()=>document.querySelector('#toast').textContent.includes('Scene C'))
  await click(apc,'.scene[data-note="83"]')
  await click(apc,'[data-note="93"]')
  await wait(apc,()=>patch.recording && document.querySelector('#apc').led(93)?.color)
  await apc.locator('#apc').focus()
  await apc.keyboard.down('w')
  await apc.waitForTimeout(170)
  await apc.keyboard.up('w')
  await click(apc,'[data-note="93"]')
  await wait(seq,()=>!patch.recording && document.querySelector('#takes').innerText.length>0)
  await click(apc,'[data-note="81"]')
  await wait(apc,()=>!patch.playing)
  await patchbay.evaluate(()=>traces.length=0)
  await click(mixer,'#recordMix')
  await click(apc,'[data-note="91"]')
  await wait(apc,()=>patch.playing && document.querySelector('#apc').led(91)?.color)
  await wait(patchbay,()=>traces.some(t=>t.input===6 && (t.bytes[0]&240)===144 && t.bytes[1]===62))
  await mixer.waitForTimeout(4350)
  await click(mixer,'#recordMix')
  await mixer.locator('#take').waitFor()
  const [file] = await Promise.all([mixer.waitForEvent('download'),click(mixer,'#take')])
  await file.saveAs('build/performance.wav')
  const pcm = fs.readFileSync('build/performance.wav')
  assert.equal(pcm.toString('ascii',0,4),'RIFF')
  assert.equal(pcm.readUInt16LE(22),2)
  assert.equal(pcm.readUInt32LE(24),48000)
  assert.equal(pcm.readUInt32LE(40),pcm.length-44)
  let peak=0,power=0,stereo=0
  for (let at=44;at<pcm.length;at+=4) {
    const l=pcm.readInt16LE(at), r=pcm.readInt16LE(at+2)
    peak=Math.max(peak,Math.abs(l),Math.abs(r))
    power+=l*l+r*r
    if (l!==r) stereo++
  }
  results.take={frames:(pcm.length-44)/4,peak,rms:Math.round(Math.sqrt(power*2/(pcm.length-44))),stereo}
  assert(results.take.rms>100 && peak<32768 && stereo>100)
  console.log('APC scenes, record, overdub playback, transport lights and stereo WAV passed',results.take)

  for (const [name,p] of Object.entries({home,mixer,apc,patchbay,sequencer:seq,synth})) await layout(p,name)
  await click(home,'#allOff')
  await wait(mixer,()=>!patch.playing && !frames.at(-1).some(Boolean))
  await click(home,'[data-preview="3"]')
  await click(patchbay,'[data-bus="2"][data-row="3"]')
  await click(home,'#moveAudio')
  await wait(mixer,()=>monitor.state==='closed' && patch.owner!==null)
  await home.evaluate(()=>frames.length=0)
  await wait(home,()=>frames.length>=10)
  assert(await home.evaluate(()=>patch.panic && frames.every(v=>!v.some(Boolean))))
  await click(home,'#allOff')
  await wait(home,()=>!patch.panic && (patch.strips[3].routes & 4))
  await click(home,'[data-preview="3"]')
  await wait(home,()=>frames.at(-1)[3]>0)
  await synth.close()
  await wait(home,()=>!patch.tabs.some(t=>t.page==='synth'))
  assert.equal(await home.evaluate(()=>patch.players[3].id),firstId)
  const reopened = await launch(home,'a.playername[href*="'+firstId+'"]')
  await reopened.keyboard.down('a')
  await wait(home,()=>frames.at(-1)[3]>0)
  await reopened.close()
  await wait(home,()=>!patch.tabs.some(t=>t.page==='synth') && frames.at(-1)[3]===0)
  await apc.locator('#apc').focus()
  await apc.keyboard.down('q')
  await wait(home,()=>frames.at(-1)[0]>0)
  await apc.close()
  await wait(home,()=>!patch.tabs.some(t=>t.page==='apc') && frames.at(-1)[0]===0)
  await click(mixer,'[data-transport="play"]')
  await wait(home,()=>patch.playing && frames.at(-1).some(Boolean))
  await seq.close()
  await wait(home,()=>!patch.score && !patch.playing && !frames.at(-1).some(Boolean))
  await home.close()
  await wait(mixer,()=>!patch.owner)
  await click(mixer,'#previewPhrase')
  await wait(mixer,()=>monitor.state==='running' && patch.owner)
  console.log('Panic, monitor transfer, editor retention and tab closure while playing passed')
  await c.close()
}

async function surfaces(browser,url) {
  const c = await browser.newContext({viewport:{width:1366,height:900}})
  c.setDefaultTimeout(4500)
  c.on('page',p=>{
    p.on('pageerror',e=>{errors.push(e.stack); console.error(p.url(),e.message)})
  })
  await c.addInitScript(observe)
  async function tab(name) {
    const p = await c.newPage()
    await p.goto(url+name+'.html')
    return open(p)
  }
  const apc = await tab('apc')
  const seq = await tab('sequencer')
  const mixer = await tab('mixer')
  await click(mixer,'#listen')
  const mode = name=>click(apc,'[data-mode="'+name+'"]')
  const pad = n=>click(apc,'.pad[data-note="'+n+'"]')
  const key = n=>click(apc,'[data-note="'+n+'"]')
  const note = n => seq.evaluate(n=>window.scoreRig.snapshot().tracks[0].steps[n],n)
  await wait(apc,()=>patch.score && patch.owner)
  await apc.check('#labels')
  await mode('Patchbay')
  await pad(33)
  await wait(mixer,()=>patch.players[1].sources & 1)
  await pad(37)
  await wait(mixer,()=>!patch.capture)
  await pad(37)
  await mode('Mixer')
  await pad(16)
  await wait(mixer,()=>patch.strips[0].level===50)
  await pad(0)
  await wait(mixer,()=>patch.strips[0].mute)
  await pad(0)
  await mode('Sends')
  await pad(16)
  await wait(mixer,()=>patch.strips[0].routes===7)
  await key(83)
  await wait(apc,()=>document.querySelector('[data-mode=Steps]').getAttribute('aria-pressed')==='true' &&
    document.querySelector('#surfaceInfo').textContent.includes('Top row'))
  assert(await note(0))
  assert.equal(await note(1),null)
  await pad(25)
  await wait(seq,()=>document.querySelector('[data-cell="0,1"]').getAttribute('aria-pressed')==='true')
  assert.equal((await note(1)).pitch,36)
  const velocity = (await note(1)).velocity
  await click(apc,'.knob[data-cc="49"]')
  await wait(seq,()=>window.scoreRig.snapshot().tracks[0].steps[1].velocity===97)
  assert.equal((await note(1)).velocity,velocity+1)
  await apc.locator('.pad[data-note="26"]').hover()
  await apc.mouse.down()
  await apc.keyboard.press('q')
  await apc.mouse.up()
  await wait(seq,()=>window.scoreRig.snapshot().tracks[0].steps[2]?.pitch===60)
  assert(!await apc.evaluate(()=>traces.some(t=>t.input===0 || t.input===1)))
  await apc.screenshot({path:'build/rig-steps.png',fullPage:true})
  await mode('Lanes')
  await pad(33)
  await wait(seq,()=>window.scoreRig.snapshot().tracks[0].steps[1]===null)
  await click(seq,'[data-cell="0,1"]')
  await wait(apc,()=>document.querySelector('#apc').led(33)?.brightness===100)
  await click(apc,'.knob[data-cc="55"]')
  await wait(seq,()=>document.querySelector('#tempo').value==='113')
  await mode('Patterns')
  await pad(0)
  await wait(seq,()=>window.scoreRig.snapshot().tracks[0].mute)
  await pad(0)
  await pad(24)
  await wait(seq,()=>window.scoreRig.snapshot().tracks[0].slot===1)
  await key(91)
  await wait(mixer,()=>patch.playing)
  await key(81)
  await wait(mixer,()=>!patch.playing)
  await mode('Play')
  await pad(0)
  await wait(apc,()=>traces.some(t=>t.input===1))
  assert.equal(await apc.locator('#apc').getAttribute('labeled'),null)
  await mode('Steps')
  assert.equal(await apc.locator('#apc').getAttribute('labeled'),'')
  await apc.setViewportSize({width:390,height:844})
  await apc.screenshot({path:'build/rig-steps-phone.png',fullPage:true})
  await mode('Play')
  console.log('APC surface exclusivity, wiring, strip levels, sends, held-step pitch, velocity, lanes, reverse edits, tempo and launches passed')
  await c.close()
}

async function links(browser,url) {
  const c = await browser.newContext({viewport:{width:390,height:844},hasTouch:true})
  c.setDefaultTimeout(5000)
  await c.addInitScript(observe)
  for (const page of ['','apc.html','sequencer.html','patchbay.html','mixer.html','synth.html']) {
    const p = await c.newPage()
    for (const gesture of ['tap','keyboard']) {
      await p.goto(url+page)
      await open(p)
      if (gesture==='tap') await p.locator('.labbrand svg').tap()
      else await p.locator('.labbrand').press('Enter')
      await p.waitForURL(new URL('/minimidi',url).href)
    }
    await p.close()
  }
  await c.close()
  console.log('Six direct pages, nested assets, phone layout, touch and keyboard Labs links passed')
}

async function main() {
  proxy.listen(0,'127.0.0.1')
  await once(proxy,'listening')
  const browser = await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-audio-input']})
  try {
    results.chromium=browser.version()
    const url = 'http://127.0.0.1:'+proxy.address().port+prefix
    await upgrade(browser,url)
    if (process.argv.includes('--upgrade')) return
    await surfaces(browser,url)
    await run(browser,url)
    await links(browser,url)
    assert.deepEqual(errors,[])
    fs.writeFileSync('build/integration.json',JSON.stringify(results,null,2)+'\n')
  } finally { await browser.close() }
}
main().catch(e=>{console.error(e);process.exitCode=1}).finally(()=>proxy.close())
