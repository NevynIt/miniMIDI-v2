// Local Chromium only. Use a silent sink and monitor the digital signal before
// a second zero gain. No audio device selection, microphone or physical MIDI.
const assert=require('node:assert/strict')
const {chromium}=require('playwright')
const fs=require('node:fs')
const {pathToFileURL}=require('node:url')
const {setTimeout: delay}=require('node:timers/promises')
const {execFileSync}=require('node:child_process')
const path=require('node:path')
const base='/minimidi/virtual-rig/'
const errors=[], results=[]
const work='build/sound-test'
const toggle='header button[data-sound]'
const logo='header a[aria-label="miniMIDI Labs"]'
const main=['','apc.html','sequencer.html','patchbay.html','mixer.html','synth.html','synth.html?new=prism']
const three=['three/','three/sequencer.html','three/synth.html']
const room=['r11/','r11/?surface']
const files=['r21/Stack.html','r48/Rehearsal.html','r89/Patch-views.html']
const cases=['r21/','r48/','r89/']

function observe() {
  const block=()=>{throw Error('Forbidden device API')}
  for(const key of ['usb','serial','hid','mediaDevices','requestMIDIAccess','bluetooth'])
    Object.defineProperty(navigator,key,{get:block})
  HTMLMediaElement.prototype.play=block
  const connect=AudioNode.prototype.connect, disconnect=AudioNode.prototype.disconnect
  AudioNode.prototype.connect=function(destination,...args){
    const c=this.context
    if (c.probe && destination===c.destination) {
      c.edge=this
      c.wired=true
      return connect.call(this,c.probe,...args)
    }
    return connect.call(this,destination,...args)
  }
  AudioNode.prototype.disconnect=function(...args){
    if (this===this.context.edge) this.context.wired=false
    return disconnect.apply(this,args)
  }
  window.monitors=[]
  window.AudioContext=class extends AudioContext {
    constructor(opts) {
      super({...opts,sinkId:{type:'none'}})
      const meter=this.createAnalyser(), zero=this.createGain()
      zero.gain.value=0
      meter.connect(zero).connect(this.destination)
      this.probe=meter
      this.peak=0
      this.pcm=[]
      monitors.push(this)
      const row=new Float32Array(meter.fftSize)
      const timer=setInterval(()=>{
        if (this.state==='closed') return clearInterval(timer)
        meter.getFloatTimeDomainData(row)
        for(const x of row) this.peak=Math.max(this.peak,Math.abs(x))
      },15)
    }
    createBufferSource() {
      const node=super.createBufferSource(), start=node.start.bind(node)
      node.start=(...args)=>{
        this.pcm.push(node.buffer)
        start(...args)
      }
      return node
    }
  }
}

async function until(page,read,why,ms=5500) {
  const deadline=Date.now()+ms
  do {
    const value=await page.evaluate(read)
    if (value) return value
    await delay(35)
  } while (Date.now()<deadline)
  throw Error(why+' at '+page.url()+' '+JSON.stringify(await page.evaluate(()=>({
    button:document.querySelector('[data-sound]')?.outerHTML, text:document.body.innerText.slice(0,320),
    states:monitors.map(c=>[c.state,c.wired,c.peak,c.pcm.length])}))))
}
async function ready(page) {
  await page.waitForSelector(toggle+':enabled')
  await page.evaluate(()=>document.fonts.ready)
  assert.equal(await page.locator(toggle).count(),1)
  assert.equal(await page.locator(toggle).innerText(),'Enable sound')
  assert.equal(await page.getAttribute(toggle,'aria-pressed'),'false')
  assert.equal(await page.locator(logo).count(),1)
  assert.equal(await page.locator(logo+' svg').count(),1)
  assert.equal((await page.locator(logo).innerText()).trim(),'miniMIDI')
  assert.equal(await page.evaluate(()=>monitors.length),0)
}
async function measure(page) {
  return until(page,()=>{const c=monitors.at(-1); return c?.peak>.00004 && c.peak},'No rendered signal')
}
async function openSound(p) {
  await p.press(toggle,'Enter')
  assert.equal(await p.locator(toggle).innerText(),'Mute sound')
  assert.equal(await p.getAttribute(toggle,'aria-pressed'),'true')
  await until(p,()=>monitors.at(-1)?.state==='running','No active context')
}
async function mute(p) {
  await p.press(toggle,'Space')
  assert.equal(await p.locator(toggle).innerText(),'Enable sound')
  assert.equal(await p.getAttribute(toggle,'aria-pressed'),'false')
  assert(await p.evaluate(()=>monitors.every(c=>!c.wired && c.edge.gain.value===0)))
  await until(p,()=>monitors.every(c=>c.state==='closed'),'Context still open')
}
async function fits(p,width,tag) {
  await p.setViewportSize({width,height:900})
  const layout=await p.evaluate(()=>{
    const rect=document.querySelector('[data-sound]').getBoundingClientRect()
    return {width:document.documentElement.scrollWidth,left:rect.x,right:rect.right}
  })
  assert(layout.width<=width && layout.left>=0 && layout.right<=width,tag+' '+width+' '+JSON.stringify(layout))
}
// Act as a second lab on the same origin. Use real browser storage events
// in both directions. The other lab has no script from Virtual Rig.
async function preference(p,url,origin,slug,trigger) {
  const other=await p.context().newPage()
  const route=origin+'/minimidi/example/'
  await other.route(route,r=>r.fulfill({contentType:'text/html',body:'Another lab'}))
  await other.goto(route)
  const write=value=>other.evaluate(v=>localStorage.setItem('minimidi.sound',v),value)
  const read=()=>other.evaluate(()=>localStorage.getItem('minimidi.sound'))
  async function shows(on) {
    await p.waitForSelector(toggle+'[aria-pressed="'+on+'"]')
    assert.equal(await p.locator(toggle).innerText(),on?'Mute sound':'Enable sound')
  }
  assert.equal(await read(),'off')
  await write('on')
  await p.goto(url)
  await p.waitForSelector(toggle+':enabled')
  await shows(true)
  await delay(100)
  assert.equal(await p.evaluate(()=>monitors.length),0,'Autoplay on '+slug)
  if (slug==='apc.html' || slug.includes('?new=')) {
    if (slug==='apc.html') await p.focus('#apc')
    const key=slug==='apc.html'?'q':'a'
    await p.keyboard.down(key)
    await measure(p)
    await p.keyboard.up(key)
  } else {
    const first={'sequencer.html':'#play','r11/':'#hold','r11/?surface':'#hold',
      'r21/':'#preview','r48/':'#preview','r89/':'#join'}
    await p.click(first[slug] || trigger)
    await measure(p)
  }

  await write('off')
  await shows(false)
  assert(await p.evaluate(()=>monitors.every(c=>!c.wired && c.edge.gain.value===0)))
  await until(p,()=>monitors[0].state==='closed','Remote mute left an open context')
  await write('on')
  await shows(true)
  await delay(80)
  assert.equal(await p.evaluate(()=>monitors.length),1,'Autoplay from a storage event')
  await other.evaluate(()=>window.addEventListener('storage',e=>{
    if (e.key==='minimidi.sound') window.preference=e.newValue
  }))
  await p.press(toggle,'Space')
  await other.waitForFunction(()=>window.preference==='off')
  assert.equal(await read(),'off')
  assert.equal(await p.evaluate(()=>monitors.length),1,'Mute created a context')
  await openSound(p)
  await other.waitForFunction(()=>window.preference==='on')
  assert.equal(await read(),'on')
  await mute(p)

  if (slug==='r48/') {
    // Same-document writes do not fire storage. A restored page must re-read.
    const restore=value=>p.evaluate(v=>{
      localStorage.setItem('minimidi.sound',v)
      dispatchEvent(new PageTransitionEvent('pageshow',{persisted:true}))
    },value)
    await restore('on')
    await shows(true)
    assert.equal(await p.evaluate(()=>monitors.length),2)
    await p.click('#preview')
    await measure(p)
    await restore('off')
    await shows(false)
    assert(await p.evaluate(()=>monitors.every(c=>!c.wired)))
    await write('on')
    await shows(true)
    await write('true')
    await shows(false)
    await write('on')
    await shows(true)
    await other.evaluate(()=>localStorage.clear())
    await shows(false)

    // Start in Stack. The already open Frame page should play on the first
    // click. Muting there must disconnect both live renders.
    await other.addInitScript(observe)
    await other.goto(origin+base+'r21/')
    await ready(other)
    await openSound(other)
    await shows(true)
    await p.click('#preview')
    await Promise.all([measure(p),measure(other)])
    await mute(p)
    await until(other,()=>!monitors[0].wired && monitors[0].state==='closed','Stack still active')
    assert.equal(await other.locator(toggle).innerText(),'Enable sound')
  }
  if (slug==='r21/') {
    await p.addInitScript(()=>Object.defineProperty(window,'localStorage',{get(){
      throw new DOMException('Storage blocked','SecurityError')
    }}))
    await p.reload()
    await ready(p)
    await openSound(p)
    await measure(p)
    await p.evaluate(()=>dispatchEvent(new PageTransitionEvent('pageshow',{persisted:true})))
    await shows(true)
    assert.equal(await read(),'off')
    await mute(p)
  }
  await other.close()
}

async function exercise(browser,origin,slug,{file='',gallery=false,standalone=false,deep=false}={}) {
  const label=(file?'file ':gallery?'gallery ':standalone?'standalone ':'Labs ')+(slug||'home')
  const root=gallery?'/gallery/virtual-rig/':base
  const index=origin+(gallery?'/gallery/':'/minimidi')
  const url=file?pathToFileURL(file).href:origin+root+slug
  const ctx=await browser.newContext({offline:!!file,permissions:[],serviceWorkers:'block',
    viewport:{width:1366,height:900}})
  const p=await ctx.newPage()
  p.setDefaultTimeout(6500)
  p.on('pageerror',err=>errors.push(label+' '+err))
  p.on('console',m=>{ if(m.type()==='error')errors.push(label+' '+m.text().slice(0,140)) })
  await p.addInitScript(observe)
  await p.route('**/*',r=>{
    const u=r.request().url()
    if (u===url || u.startsWith('blob:')) return r.continue()
    if (!file && u===index) return r.fulfill({body:'Labs index fixture',contentType:'text/plain'})
    if (!file && new URL(u).origin===origin) return r.continue()
    errors.push('Unexpected request '+u)
    return r.abort()
  })
  try {
    await p.goto(url)
    await ready(p)
    const click=sel=>p.click(sel)
    // These actions must remain independent of opting into audio.
    if (!slug) await click('[data-preview="0"]')
    if (slug==='apc.html') { await p.focus('#apc'); await p.keyboard.press('q') }
    if (slug==='sequencer.html') { await click('#play'); await click('#stop') }
    if (slug==='patchbay.html') await click('#diagram')
    if (slug==='mixer.html') await click('[data-mix=mute][data-row="0"]').then(()=>click('[data-mix=mute][data-row="0"]'))
    if (slug.includes('?new=')) await p.keyboard.press('a')
    if (slug.startsWith('r11/')) { await click('#hold'); await click('#hold') }
    if (slug==='three/') { await click('#chord'); await click('#chord') }
    if (slug==='three/sequencer.html') await click('#replay')
    if (slug==='r89/') await click('#join')
    await delay(80)
    assert.equal(await p.evaluate(()=>monitors.length),0,label+' autoplay')
    await openSound(p)
    const trigger=main.includes(slug)?'#previewPhrase':({
      'three/':'#phrase','three/sequencer.html':'#replay','three/synth.html':'#preview',
      'r11/':'#phrase','r11/?surface':'#phrase'
    })[slug]
    if (trigger) await click(trigger)
    const peak=await measure(p)
    if (cases.includes(slug)) {
      const shape=await p.evaluate(()=>{ const b=monitors[0].pcm[0]; return [b.numberOfChannels,b.length,b.sampleRate] })
      assert.deepEqual(shape,slug==='r89/'?[2,1024,48000]:[1,240000,48000])
    }
    if (deep && slug==='r21/') {
      for (const score of ['0','1']) for (const fault of ['clean','slow','drop','restartC','restartB','stale']) {
        await p.selectOption('#score',score)
        await p.selectOption('#fault',fault)
        await click('#preview')
        await checkTrack(p)
      }
    }
    if (deep && slug==='r48/') {
      const ids=await p.locator('#select option').evaluateAll(rows=>rows.map(r=>r.value))
      assert.equal(ids.length,10)
      for (const id of ids) {
        await click('[data-id="'+id+'"]')
        await click('#preview')
        await checkTrack(p)
      }
    }
    if (deep && slug==='r48/') {
      const file=p.waitForEvent('download')
      await click('#audio')
      const wav=fs.readFileSync(await (await file).path()).subarray(44)
      const pcm=await p.evaluate(()=>{
        const data=monitors[0].pcm.at(-1).getChannelData(0)
        const words=Int16Array.from(data,x=>x*32768)
        const raw=new Uint8Array(words.buffer)
        let bytes=''
        for(let i=0;i<raw.length;i+=4096) bytes+=String.fromCharCode(...raw.subarray(i,i+4096))
        return btoa(bytes)
      })
      assert.ok(wav.equals(Buffer.from(pcm,'base64')),'Preview differs from the selected WAV')
    }
    if (deep && slug==='r89/') {
      await click('[data-view=matrix]')
      for (const id of [6,9,12,15,18]) await click('[data-patch="'+id+'-23"]')
      const at=await p.evaluate(()=>monitors[0].pcm.length)
      await delay(190)
      assert(await p.evaluate(n=>{
        const blocks=monitors[0].pcm.slice(n+1)
        return blocks.length>0 && blocks.every(b=>b.getChannelData(0).some(Boolean) && !b.getChannelData(1).some(Boolean))
      },at),'Unplugging Main R should stop only the right channel')
    }
    if (deep && slug==='synth.html?new=prism') {
      const kinds=await p.locator('#program option').evaluateAll(rows=>rows.map(r=>r.value))
      assert.equal(kinds.length,10)
      for (const kind of kinds) {
        await p.selectOption('#program',kind)
        await delay(120)
        await p.evaluate(()=>monitors[0].peak=0)
        await click('#previewPhrase')
        await measure(p)
      }
    }
    if (deep) {
      for (const width of [320,390,768,1220]) await fits(p,width,label)
      await p.evaluate(()=>window.scrollTo(0,0))
      await p.screenshot({path:work+'/'+slug.replace(/[^a-z0-9]/gi,'_')+'-on.png'})
    }
    await mute(p)
    if(trigger && !['#previewPhrase','#preview'].includes(trigger)) await click(trigger)
    await delay(75)
    assert.equal(await p.evaluate(()=>monitors.length),1)
    if (deep) {
      // Synchronous cancellation also covers a pending resume/module load.
      await p.evaluate(()=>{const b=document.querySelector('[data-sound]'); b.click(); b.click()})
      await until(p,()=>monitors.length===2 && monitors.every(c=>c.state==='closed'&&!c.wired),'Startup race')
      assert.equal(await p.locator(toggle).innerText(),'Enable sound')
    }
    if (!file) {
      assert.equal(await p.locator(logo).evaluate(a=>a.href),index)
      await p.press(logo,'Enter')
      await p.waitForURL(index)
      if (!gallery && !standalone) await preference(p,url,origin,slug,trigger)
      await p.goto(url)
      await ready(p)
      await click(logo+' svg')
      await p.waitForURL(index)
    }
    assert.deepEqual(errors,[])
    console.log(label,peak.toFixed(5))
    results.push({page:label,peak})
  } finally { await ctx.close() }
}
async function checkTrack(page) {
  assert(await page.evaluate(()=>{
    const b=monitors[0].pcm.at(-1)
    return b.getChannelData(0).some(x=>x!==0) && document.querySelector('#soundStatus').textContent.startsWith('Playing')
  }))
}
async function gallery(browser) {
  const root=path.resolve(work,'showcase'), folder=path.join(root,'virtual-rig')
  fs.mkdirSync(folder,{recursive:true})
  fs.cpSync('web',folder,{recursive:true})
  fs.copyFileSync('build/r21/Stack.html',path.join(folder,'Stack.html'))
  execFileSync('python3',['../../docs/showcase/navigation.py',root])
  const server=require('node:http').createServer((req,res)=>{
    const u=new URL(req.url,'http://localhost').pathname
    const name=path.resolve(root,u.slice('/gallery/'.length)+(u.endsWith('/')?'index.html':''))
    if(!u.startsWith('/gallery/') || !name.startsWith(folder+'/') || !fs.existsSync(name))
      return res.writeHead(404).end()
    const mime={'.html':'text/html; charset=utf-8','.js':'text/javascript','.wasm':'application/wasm',
      '.css':'text/css','.woff2':'font/woff2'}
    res.writeHead(200,{'Content-Type':mime[path.extname(name)]||'application/octet-stream'})
    res.end(fs.readFileSync(name))
  })
  server.listen(0,'127.0.0.1')
  await require('node:events').once(server,'listening')
  try {
    for(const slug of [...main,...three,'Stack.html'])
      await exercise(browser,'http://127.0.0.1:'+server.address().port,slug,{gallery:true})
  } finally {server.close();server.closeAllConnections()}
}

;(async()=>{
  fs.mkdirSync(work,{recursive:true})
  const browser=await chromium.launch({args:['--mute-audio','--disable-audio-output','--disable-audio-input',
    '--disable-background-networking','--disable-component-update','--no-first-run']})
  const live=process.argv.includes('--live'), quick=process.argv.includes('--quick')
  const {serveLabs}=await import('../build/r11/hosted.mjs')
  const {listen}=await import('../build/r11/server.mjs')
  let app,local
  try {
    console.log('Muted Chromium',browser.version())
    if (!live) app=await serveLabs({bind:'127.0.0.1',port:0})
    const origin=live?'http://127.0.0.1:8106':new URL(app.url).origin
    for(const slug of [...main,...three,...room,...cases])
      await exercise(browser,origin,slug,{deep:!live&&!quick})
    if (!live && !quick) {
      local=await listen()
      for (const slug of room) await exercise(browser,new URL(local.url).origin,slug,{standalone:true})
      for (const [i,file] of files.entries()) await exercise(browser,'',cases[i],{file:'build/'+file})
      await gallery(browser)
    }
    fs.writeFileSync(work+(live?'/live.json':'/checks.json'),JSON.stringify(results,null,2))
    console.log(results.length,'checks passed for opt-in, digital signal, immediate mute and navigation')
    console.log('Shared preference and first interaction passed on all 15 Labs paths')
  } finally {
    await app?.stop()
    await local?.stop()
    await browser.close()
  }
})().catch(err=>{console.error(err,errors); process.exitCode=1})
