const assert=require('node:assert/strict')
const {chromium}=require('playwright')
const fs=require('node:fs')
const {pathToFileURL}=require('node:url')
const {createHash}=require('node:crypto')
const out='../build/r48/'
const doc=out+'Rehearsal.html'
const saved=JSON.parse(fs.readFileSync('results/summary.json'))
const sha=bytes=>createHash('sha256').update(bytes).digest('hex')
const prefix='/minimidi/virtual-rig/'
const errors=[]

async function inspect(browser,origin='') {
  const ctx=await browser.newContext({offline:!origin,permissions:[],serviceWorkers:'block',
    viewport:{width:1366,height:900},acceptDownloads:true})
  const p=await ctx.newPage()
  p.setDefaultTimeout(5000)
  p.on('pageerror',err=>errors.push(err.stack))
  p.on('console',m=>{if(m.type()==='error')errors.push(m.text())})
  await p.addInitScript(()=>{
    window.blocked=[]
    function forbid() { window.blocked.push('forbidden API'); throw Error('Forbidden API') }
    for (const prop of ['Audio','AudioContext','webkitAudioContext','OfflineAudioContext','RTCPeerConnection','WebSocket'])
      Object.defineProperty(window,prop,{value:forbid})
    for (const prop of ['mediaDevices','requestMIDIAccess','usb','serial','hid','bluetooth'])
      Object.defineProperty(navigator,prop,{get:forbid})
    HTMLMediaElement.prototype.play=forbid
  })
  const local=pathToFileURL(doc).href
  const url=origin?origin+prefix+'r48/':local
  await p.route('**/*',r=>{
    const u=r.request().url()
    if(u===local || u.startsWith('blob:')) return r.continue()
    if(origin && u===origin+'/minimidi') return r.fulfill({body:'Labs index fixture',contentType:'text/plain'})
    if(origin && new URL(u).origin===origin) return r.continue()
    errors.push('Unexpected request '+u)
    return r.abort()
  })
  const content=selector=>p.locator(selector).textContent()
  const checkFrame=async f=>assert.equal(await p.inputValue('#frame'),String(f))
  const jump=async f=>{
    await p.fill('#frame',String(f))
    await p.press('#frame','Enter')
    await checkFrame(f)
  }
  const take=async id=>{
    const wait=p.waitForEvent('download')
    await p.click(id)
    return fs.readFileSync(await (await wait).path())
  }
  const select=async id=>p.click('[data-id="'+id+'"]')
  const fits=async width=>{
    await p.setViewportSize({width,height:900})
    assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),'overflow at '+width)
  }
  if(origin) {
    for(const path of ['/r48/','/r48/index.html',prefix+'r48/',prefix+'r48']) {
      const response=await fetch(origin+path)
      assert.equal(response.status,200)
      assert.equal(await response.text(),fs.readFileSync(doc,'utf8'))
      assert.match(response.headers.get('permissions-policy'),/midi=\(\)/)
    }
    for(const path of ['r48/replay.cpp','r48/inputs.json','r48/results/summary.json','r48/rig.wasm','r48/browser.cjs'])
      assert.equal((await fetch(origin+prefix+path)).status,404)
    await p.goto(origin+prefix)
    await p.locator('.rehearsalLink').waitFor()
    assert.equal(await p.locator('.rehearsalLink').evaluate(a=>a.href),url)
    assert.equal(await p.locator('.roomLink').evaluate(a=>a.href),origin+prefix+'r11/')
    await fits(360)
    await fits(1366)
  }
  await p.goto(url)
  await p.locator('#desk').waitFor()
  await p.evaluate(()=>document.fonts.ready)
  await checkFrame(70432)
  assert.equal(await content('#scenario'),'Stale USB route')
  assert.match(await content('#differences'),/^0 changed/)
  assert.equal(await content('#pc1 strong'),'C4')
  assert.equal(await content('#pc2 strong'),'C4')
  assert.equal(await p.locator('#lane b').count(),16)
  await p.screenshot({path:out+(origin?'hosted':'desktop')+'.png'})
  await jump(2210*32)
  assert.equal(await content('#pc1 strong'),'Clear')
  assert.equal(await content('#pc2 strong'),'C4')
  await jump(2240*32)
  assert.equal(await content('#pc2 strong'),'Clear')
  await select('reference')
  assert.equal(await content('#keys'),'D4 A4')
  await p.locator('.event').filter({hasText:'Old grant'}).click()
  assert.match(await content('#checks'),/Stale grant/)
  assert.equal(await p.locator('#lane .C').count(),0)
  await jump(599*32)
  await p.click('#panic')
  await jump(600*32)
  await p.click('#resume')
  assert.equal(await content('#keys'),'Clear')
  await jump(1162*32)
  assert.equal(await content('#keys'),'A4')
  await select('frame')
  await checkFrame(70317)
  assert.match(await content('#differences'),/^5 changed/)
  for(let i=0;i<4;i++) assert.equal(await content('#sample'+i),'0')
  await p.locator('.event').filter({hasText:'Delayed repeat'}).click()
  await checkFrame(82413)
  await p.click('#focus')
  await checkFrame(70317)
  await select('grant')
  assert.match(await content('#grant'),/No active/)
  assert.equal(await content('#keys'),'D5')
  await select('midi')
  assert.match(await content('#checks'),/MIDI error/)
  await select('missing')
  assert.equal(await content('#keys'),'C5')
  assert.equal(await content('#other'),'Compare Clear')
  assert.match(await content('#differences'),/^0 changed/)
  await select('pedal')
  await jump(2210*32)
  assert.match(await content('#pc1'),/Sustained/)
  await select('pair')
  await p.click('#play')
  await p.evaluate(()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve))))
  assert(Number(await p.inputValue('#frame'))>70720)
  await p.click('#play')
  await p.selectOption('#zoom','240000')
  await p.locator('#waveform').click({position:{x:1,y:55}})
  assert(Number(await p.inputValue('#frame'))<500)
  await p.press('#scrub','End')
  await checkFrame(239999)
  await select('stuck')
  assert.equal(await content('#pc2 strong'),'C4')
  await p.click('#panic')
  await checkFrame(72320)
  assert.equal(await content('#state'),'Panic latched')
  assert.equal(await content('#pc2 strong'),'Clear')
  assert(await p.isDisabled('#resume'))
  await jump(76801)
  await p.click('#resume')
  await checkFrame(76800)
  await jump(2475*32)
  assert.equal(await content('#pc2 strong'),'D4')
  const expected=saved.cases.find(c=>c.id==='panic')
  assert.equal(sha(await take('#owners')),expected.ownership)
  for(let i=0;i<4;++i){
    await p.selectOption('#tap',String(i))
    const wav=await take('#audio')
    assert.equal(wav.readUInt32LE(24),48000)
    assert.equal(wav.readUInt16LE(22),1)
    assert.equal(wav.readUInt16LE(34),16)
    assert.equal(sha(wav.subarray(44)),expected.tracks[i].sha256)
  }
  await p.click('#reset')
  assert.equal(await content('#pc2 strong'),'C4')
  await select('panic')
  assert.equal(await content('#state'),'Panic latched')
  const copy=await take('#save')
  assert(copy.toString().includes('WebAssembly.instantiate'))
  await p.goto(url)
  await p.locator('#desk').waitFor()
  for (const width of [1024,940,768,510,375,350,320]) await fits(width)
  await fits(375)
  await p.selectOption('#select','missing')
  assert.equal(await content('#keys'),'C5')
  await p.screenshot({path:out+'mobile.png'})
  assert.deepEqual(await p.evaluate(()=>blocked),[])
  if(origin) {
    for(const keyboard of [true,false]){
      await p.goto(url)
      const link=p.getByRole('link',{name:'miniMIDI Labs'})
      if(keyboard) await link.press('Enter')
      else await link.locator('svg').click()
      await p.waitForURL(origin+'/minimidi')
      assert.equal(await content('body'),'Labs index fixture')
    }
  } else {
    fs.writeFileSync(out+'download.html',copy)
    const page=await ctx.newPage()
    page.on('pageerror',e=>errors.push(e.message))
    await page.goto(pathToFileURL(out+'download.html').href)
    await page.locator('#desk').waitFor({timeout:3000})
    assert.equal(await page.locator('#scenario').textContent(),'Stale USB route')
  }
  await ctx.close()
  assert.deepEqual(errors,[])
  console.log(origin||'Offline file','passed all scenarios, Panic, PCM and CSV downloads, layout and navigation checks')
}
;(async()=>{
  const browser=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-audio-input',
    '--disable-background-networking','--disable-component-update','--no-first-run']})
  let runtime
  try {
    console.log('Chromium',browser.version())
    if(process.argv.includes('--hosted')){
      const {serveLabs}=await import('../build/r11/hosted.mjs')
      runtime=await serveLabs({bind:'127.0.0.1',port:0})
      await inspect(browser,new URL(runtime.url).origin)
    } else if(process.argv.includes('--live')) {
      const os=require('node:os')
      const ip=Object.values(os.networkInterfaces()).flat().find(i=>!i.internal&&i.family==='IPv4').address
      await inspect(browser,'http://'+ip+':8106')
    } else await inspect(browser)
  } finally {await runtime?.stop(); await browser.close()}
})().catch(err=>{console.error(err,errors);process.exitCode=1})
